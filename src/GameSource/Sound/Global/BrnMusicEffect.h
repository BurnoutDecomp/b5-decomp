#ifndef BRN_SOUND_LOGIC_BRN_MUSIC_EFFECT_H
#define BRN_SOUND_LOGIC_BRN_MUSIC_EFFECT_H

#include "types.hpp"
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameSource/Gui/Events/BrnGuiEventAudioTrax.h"   // GuiEventAudioTraxPlayOrder
#include "GameSource/Sound/Module/LogicModule/BrnEffectObject.h"
#include "GameSource/Sound/Streaming/BrnIStreamUser.h"

namespace BrnGameState { namespace GameStateModuleIO { struct GameModeOutputInterface; } }

namespace BrnSound
{
namespace Module { struct SoundLogicModule; }
namespace Logic
{
extern bool KB_MUSIC_MUTE;
extern f32 KF_MUSIC_HIGH_PASS_ORDER;
extern f32 KF_MUSIC_LOW_PASS_ORDER;
extern f32 KF_MUSIC_HIGH_PASS_Q;
extern f32 KF_MUSIC_LOW_PASS_Q;
extern f32 KF_JUMP_HPF_OPEN_FREQUENCY;
extern f32 KF_JUMP_HPF_OPEN_TIME;
extern f32 KF_JUMP_HPF_CLOSE_TIME;
namespace Streaming { class StreamingStateManager; }
struct MixerControl;   // BrnMixerControl.h -- the +0x230 controller (effect id 0)

class MusicStream : public Streaming::IStreamUser
{
public:
    enum EState
    {
        E_STOPPED = 0,
        E_PLAYING = 1,
        E_STOP_REQUESTED = 2,
        E_FADING_OUT = 3,
        E_PAUSING = 4
    };

    MusicStream();
    void Construct();
    // DWARF BrnMusicEffect.h:901, header-inline (ARTIST has no out-of-line copy: every caller expands it, e.g.
    // HUDEffect::Attach 0x8269C484..0x8269C4F8 and MusicEffect::Attach 0x8269CC60): the stream stopped and
    // silent, the low-pass fully open, then the voice-stage pair cleared.
    bool Prepare(u32 auPriority)
    {
        meState = E_STOPPED;
        mfFadeTime = 0.0f;
        mfFadeDuration = 0.0f;
        mfVolume = 0.0f;
        mfHighPassFrequency = 0.0f;
        mfLowPassFrequency = 96000.0f;
        muPriority = auPriority;
        mbStreamPaused = false;
        mbSongQueued = false;
        mu8QueuedOutputSlot = 0;
        mu8OutputSlot = 0;
        meVoiceWrapperUpdateStage.Flush(CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_IDLE);
        return true;
    }
    void Queue(CgsSound::Playback::Name aContentSpec,
               CgsSound::Logic::Module* apModule, u8 auOutputSlot);
    void Stop(f32 afFadeOut = 0.25f);
    void Update(Streaming::StreamingStateManager* apStreamingManager, f32 afDeltaTime);
    void SetSongQueued(bool abSongQueued);
    u8 GetOutputSlot() const { return mu8OutputSlot; }
    void SetPriority(u32 auPriority) { muPriority = auPriority; }
    void SetVolume(f32 afVolume) { mfVolume = afVolume; }
    void SetHighPassFreq(f32 afFrequency) { mfHighPassFrequency = afFrequency; }
    void SetLowPassFreq(f32 afFrequency) { mfLowPassFrequency = afFrequency; }

    // ---- the three X360-INLINED stream idioms MusicEffect uses ------------------
    // Every MusicEffect call site folds these by hand; they are named here so the
    // effect reads like the console's source instead of repeating the bit patterns.
    //
    // (a) "playing or waiting to play" -- `meState == E_PLAYING || meState == E_PAUSING
    //     || mbSongQueued`, the guard in front of most of the console's stops
    //     (e.g. MusicEffect::Notify @0x826BBAF8 case 10, UpdateParams @0x826FE5C8 case 1).
    bool IsPlaying() const
    {
        return meState == E_PLAYING || meState == E_PAUSING || mbSongQueued;
    }
    // (b) the folded Stop: `if (meState in [E_PLAYING..E_PAUSING]) { mfFadeDuration = f;
    //     meState = E_STOP_REQUESTED; } mbSongQueued = false;`.  NOT MusicStream::Stop():
    //     the console writes mbSongQueued directly (no SetSongQueued assert) and does not
    //     reset mfFadeTime here -- Update()'s E_STOP_REQUESTED arm does that next tick.
    void StopAndUnqueue(f32 afFadeOut)
    {
        if (meState == E_PLAYING || meState == E_STOP_REQUESTED ||
            meState == E_FADING_OUT || meState == E_PAUSING)
        {
            mfFadeDuration = afFadeOut;
            meState = E_STOP_REQUESTED;
        }
        mbSongQueued = false;
    }
    // (c) the folded Pause/duck: `if (meState == E_PLAYING || meState == E_PAUSING)
    //     { mfFadeTime = 0; mfFadeDuration = f; meState = E_PAUSING; }` -- fade the voice
    //     out over f and then internally pause it (Update()'s E_PAUSING arm, X360
    //     MusicStream::Update @0x826871F8 case 4).
    void PauseWithFade(f32 afFadeOut)
    {
        if (meState == E_PLAYING || meState == E_PAUSING)
        {
            mfFadeTime = 0.0f;
            mfFadeDuration = afFadeOut;
            meState = E_PAUSING;
        }
    }
    void SetStreamPaused(bool abPaused) { mbStreamPaused = abPaused; }
    // (d) the RESUME half of (c). PauseWithFade -> Update()'s E_PAUSING arm leaves the
    //     stream in E_PLAYING with mbInternalPause SET; only this clears it again, and
    //     UpdateVoiceParams turns the pair into the voice's PauseControl. The X360
    //     writes the byte inline: UpdateParams @0x826FE5C8 case 1/14 does
    //     `if (!Secondary.IsPlaying()) *(this + 260) = 0` -- +260 is the EA Trax
    //     stream's mbInternalPause (its base +88), NOT mbStreamPaused (+261, which the
    //     prologue writes unconditionally for all three streams).
    void SetInternalPaused(bool abPaused) { mbInternalPause = abPaused; }
    // Either pause byte holds the voice's PauseControl at 1 (UpdateVoiceParams). The
    // X360 tests them as a pair -- ProcessUpdate @0x826F6D70 `*(a1+261) || *(a1+260)`.
    bool IsPaused() const { return mbStreamPaused || mbInternalPause; }
    EState GetState() const { return meState; }

    // ---- X360 MusicStream +0x04 / +0x08 -----------------------------------------
    // GetCreateParams @0x82687368 returns `this + 12`, so two words sit BETWEEN the
    // IStreamUser vptr and mCreateParams: the voice's CURRENT and PREVIOUS update stage.
    // UpdateVoiceParams @0x826BB6F0 opens with
    //     *(this + 8) = *(this + 4);  *(this + 4) = voice.meUpdateStage;   // VoiceWrapper +0x48
    // MusicEffect::Attach @0x8269CC60 zeroes both on all four streams, and UpdateParams
    // @0x826FE5C8 case 12 (@0x826FF694..6D0) posts GuiOut 504 -- "menu-stream audio
    // ready", the MovieManager's WAITING_FOR_AUDIO -> PLAYING trigger -- on the
    // transition into VoiceWrapper::E_UPDATE_STAGE_PLAYING, not on steady stages.
    bool HasVoiceStartedPlaying() const
    {
        return meVoiceWrapperUpdateStage.HasChangedTo(CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_PLAYING);
    }

    const CgsSound::Logic::VoiceWrapper::CreateParams& GetCreateParams() const ;
    void UpdateVoiceParams(CgsSound::Logic::VoiceWrapper& arVoice,
                           f32 afGain, f32 afElapsedTime) ;
    void StreamStopped() ;

private:
public:
    // DWARF BrnMusicEffect.h:63 `DataPoint<VoiceWrapper::E_UPDATE_STAGE> meVoiceWrapperUpdateStage` (public): current at +0x04,
    // previous at +0x08 (see HasVoiceStartedPlaying). Prepare flushes it through the DataPoint member, which is what makes ARTIST's
    // inlined Prepare address every field through the stream's own pointer (0x8269CD44..0x8269CE20, HUDEffect::Attach 0x8269C49C).
    CgsSound::Utils::DataPoint<CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE> meVoiceWrapperUpdateStage;
private:
    CgsSound::Logic::VoiceWrapper::CreateParams mCreateParams;   // +0x0C
    EState meState;
    f32 mfFadeTime;
    f32 mfFadeDuration;
    f32 mfVolume;
    f32 mfHighPassFrequency;
    f32 mfLowPassFrequency;
    u32 muPriority;
    bool mbInternalPause;
    bool mbStreamPaused;
    bool mbSongQueued;
    u8 mu8QueuedOutputSlot;
    u8 mu8OutputSlot;


};

class MusicEffect : public BrnEffectObject
{
public:
    enum EJunkyardAmbience
    {
        E_JUNKYARD_AMBIENCE_NONE = 0,
        E_JUNKYARD_AMBIENCE_NEW_PROFILE = 1,
        E_JUNKYARD_AMBIENCE_STANDARD = 2,
        E_JUNKYARD_AMBIENCE_COUNT = 3
    };

    // DWARF BrnMusicEffect.h:571 -- the music JUMP HIGH-PASS: an exponential frequency
    // sweep the EA Trax stream's high-pass follows while the player is airborne
    // (message 14 opens it towards KF_JUMP_HPF_OPEN_FREQUENCY, closes it back to the
    // 230 Hz rest). 24 bytes at MusicEffect+0x34. Bodies in BrnMusicEffect.cpp:
    //   Prepare @0x82687480 (export hole; read from the image), Release @0x82687648,
    //   Update @0x826877E0. Construct is the inlined seed in MusicEffect::Attach
    //   @0x8269CE48 (state 1, start 230 Hz, current 0); the ctor @0x826C8DB4 zeroes
    //   the state (DESTRUCTED).
    struct JumpHpf
    {
        enum EJumpFilterState
        {
            E_JUMPHPFSTATE_DESTRUCTED  = 0,
            E_JUMPHPFSTATE_CONSTRUCTED = 1,
            E_JUMPHPFSTATE_IDLE        = 2,
            E_JUMPHPFSTATE_OPENING     = 3,
            E_JUMPHPFSTATE_OPEN        = 4,
            E_JUMPHPFSTATE_CLOSING     = 5,
            E_JUMPHPFSTATE_MAX         = 6
        };

        JumpHpf() : meState(E_JUMPHPFSTATE_DESTRUCTED), mfStartFrequency(0.0f),
                    mfFrequencyGain(0.0f), mfCurrentFrequency(0.0f), mfTimeThrough(0.0f),
                    mfTime(0.0f) {}

        void Construct();                                  // :574 (inlined @0x8269CE48)
        bool Prepare(f32 afTargetFrequency, f32 afTime);   // :579 @0x82687480
        void Update(f32 afDeltaTime);                      // :583 @0x826877E0
        bool Release(f32 afTime);                          // :587 @0x82687648
        void Destruct();                                   // :590
        f32  GetFrequency() const { return mfCurrentFrequency; }   // :593 (+0xC, read by ProcessUpdate @ this+0x40)

    private:
        EJumpFilterState meState;          // +0x00
        f32              mfStartFrequency; // +0x04
        f32              mfFrequencyGain;  // +0x08  target / start (the sweep's ratio)
        f32              mfCurrentFrequency; // +0x0C
        f32              mfTimeThrough;    // +0x10
        f32              mfTime;           // +0x14
    };

    // The music-type discriminant GetMusicType @0x8269CE70 returns and UpdateParams
    // @0x826FE5C8 switches on. The values are the console's own switch labels; the
    // names are from the arm each one drives (every one of them is attested by the
    // stream + output slot it queues, e.g. type 2 -> GetEventStartContentSpec on
    // mSecondaryStream slot 2). Types 7/8/9/10/13 never appear in either function.
    enum EMusicType
    {
        E_MUSIC_TYPE_NONE             = 0,
        E_MUSIC_TYPE_EATRAX_IN_GAME   = 1,   // EA Trax, inside a game mode
        E_MUSIC_TYPE_EVENT_START      = 2,
        E_MUSIC_TYPE_EVENT_END        = 3,
        E_MUSIC_TYPE_JUNKYARD         = 4,   // (UpdateParams case 4: nothing to do)
        E_MUSIC_TYPE_CAR_UNLOCKED     = 5,
        E_MUSIC_TYPE_PICTURE_PARADISE = 6,
        E_MUSIC_TYPE_SHOWTIME         = 11,
        E_MUSIC_TYPE_MENU             = 12,
        E_MUSIC_TYPE_EATRAX_FREEBURN  = 14   // EA Trax, no game mode running
    };

    // EA Trax play order, set by sound message 11 (GUI event 462, GuiEventAudioTraxPlayOrder). SelectSong
    // @0x8269D5E8 branches on it: ETraxPlayOrderMode RANDOM (1) is shuffle (random pick, never the current
    // song), SEQUENTIAL (0) walks forward from the current index; anything else asserts. ARTIST's assert text
    // spells the enum `PlayOrderMessage::E_TRAX_PLAY_ORDER_MODE_SEQUENTIAL == mePlayOrder` (0x820AFA58).
    typedef BrnGui::GuiEventAudioTraxPlayOrder PlayOrderMessage;

    // X360 MusicEffect + 0x1CC. The EA Trax playlist state.
    struct EaTraxData
    {
        // DWARF BrnMusicEffect.h:47 (member typedef of EaTraxData, named by UpdateSongs' lpAvailableSongs).
        typedef CgsContainers::FastBitArray<128> EATraxArrayType;

        EaTraxData();
        bool Prepare(Module::SoundLogicModule* apLogicModule);

        // X360 0x8269D5E8, DWARF BrnMusicEffect.h:537 `int32_t SelectSong(int32_t, EMusicType) const`. Return the
        // index of the next song to play out of [0, liTotalSongs), or -1 when no song is both still "remaining"
        // and enabled for this music type. leCurrentMusicType picks which enabled-song mask is used.
        s32 SelectSong(s32 liTotalSongs, s32 leCurrentMusicType) const;
        // X360 0x8269DF30. Assert the song is still in mRemainingSongs, clear its bit
        // (so the playlist does not repeat it) and record it as the current song.
        void SetCurrentSong(s32 aiSong);

        // +0x00 / +0x10: the two enabled-song masks the GUI publishes with sound
        // message 7 (GUI event 458 GuiEventAudioTraxUpdate). SelectSong picks
        // mAvailableInFreeBurnSongs for music type 14 and mAvailableInEventSongs for every other
        // type (X360 0x8269D5E8: `if (aeMusicType == 14) mask = this + 0x10`).
        // Notify @0x826BBAF8 case id 7 fills them from the payload: the payload's
        // SECOND 16 bytes (+0x10) land at +0x00 and its FIRST 16 (+0x00) at +0x10.
        EATraxArrayType mAvailableInEventSongs;     // +0x00
        EATraxArrayType mAvailableInFreeBurnSongs;  // +0x10
        // +0x20: songs not yet played this cycle. Set to all-ones by message 7 and
        // restored wholesale by message 8 (GUI 459, the saved "last played" state).
        EATraxArrayType mRemainingSongs;            // +0x20
        // DWARF BrnMusicEffect.h:552, :561. Message 9 rotates the two preview indices.
        CgsSound::Utils::DataPoint<s32> mPreviewTrack; // +0x30
        const CgsSound::Utils::DataPoint<s32>& GetPreviewTrack() const { return mPreviewTrack; }
        s32 miSongIndex;           // +0x38  SetCurrentSong's record
        Module::SoundLogicModule* mpLogicModule;  // +0x3C
        PlayOrderMessage::ETraxPlayOrderMode mePlayOrder;  // +0x40  message 11 (GUI 462)
        bool mbPendingChange;        // +0x44
        bool mbPlayFromEATraxSlider; // +0x45
    };

    MusicEffect();
    virtual ~MusicEffect();
    CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* GetTypeInfo() const ;
    const char* GetTypeName() const ;
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* GetStaticTypeInfo();
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> sTypeInfo;   // DWARF: static data member (ARTIST 0x82F2F8AC)
    static CgsSound::Logic::EffectObject* CreateObject(u32 auType);
    bool Attach() ;
    bool Detach() ;   // PS3 BrnMusicEffect.cpp:989..:997, ARTIST 0x826F6FA0
    void UpdateParams(f32 afDeltaTime) ;
    void ProcessUpdate() ;
    void Notify(const CgsSound::Io::MessageHeader* apMessage) ;

    // @ 0x82685D38: `return (a2 == 0) - 1;` -- controller slot 0 is effect-control id 0
    // (MixerControl, whose ClassTypeInfo ObjectID is 0), every other slot ends the
    // State::CreateSFXCtrls walk.
    s32 GetController(s32 aiIndex) ;
    // @ 0x826873A0: assert the control's effect id is 0 ("Unexpected control.",
    // BrnMusicEffect.cpp:483 -- the console tests `(*(ctrl+20) & 0x7F0) != 0`, which is
    // GetEffectID() != 0), then store it at this+0x230 (`result[140] = a2 - 4`, the
    // primary-base adjustment of the EffectBase sub-object pointer).
    void AttachController(CgsSound::Logic::EffectBase* apController) ;

    // X360 0x82687408. True while the player's own soundtrack (the dashboard music
    // player) owns playback, in which case the game must not start a song of its own.
    // On the PC build there is no XMP session, so this is always false -- the console
    // body is `XMPTitleHasPlaybackControl(&lb); return lb == 0;`.
    static bool IsCustomSoundtrackActive();

private:
    // X360 0x8269CE70. Derive the music type from the sound root input's game-mode
    // interface, the pending one-shot type and the junkyard ambience.
    s32 GetMusicType(const void* apGameModeInterface) const;
    // X360 0x8269D260. Drop the current song if the playlist stopped allowing it, and
    // take it out of mRemainingSongs. Runs only when message 7/8 changed the playlist.
    void UpdateSongs();

    // @0x826F6FD0 -- the EA Trax menu's per-track AUDITION. UpdateParams calls it every
    // frame right after UpdateSongs; it only does anything on the frame the GUI changes
    // which track is being previewed (sound message 9 / GUI event 460).
    void UpdatePreviewTrack(bool abCustomSoundtrack);
    // X360 0x826BB9B0. A menu-stream name passes straight through unless it is the
    // "intro" video sentinel (dword_830080AC, dynamically initialised to MakeHash("intro")),
    // which resolves through the stream mappings + languagestreamconfiguration to the
    // stream for meLanguage (the localised INTRO[_XX].SNS).
    CgsSound::Playback::Name GetStreamFromVideoName(CgsSound::Playback::Name lVideoName);
    // DecFIGS BrnMusicEffect.h:371..424. ARTIST 0x8269D130 reads mbWonEvent at +4.
    struct FinishData
    {
        void Update(s32 liRank, bool lbWonEvent)
        {
            miRank = liRank;
            mbWonEvent = lbWonEvent;
            mbValid = true;
        }
        bool IsValid() const { return mbValid; }
        void Invalidate() { mbValid = false; }
        s32 GetRank() const { return miRank; }
        bool GetWonEvent() const { return mbWonEvent; }

    private:
        s32 miRank;
        bool mbWonEvent;
        bool mbValid;
    };

    static const CgsSound::Playback::Name GetEventStartContentSpec(
        const BrnGameState::GameStateModuleIO::GameModeOutputInterface* lpGameModeInterface);
    static const CgsSound::Playback::Name GetEventEndContentSpec(
        const BrnGameState::GameStateModuleIO::GameModeOutputInterface* lpGameModeInterface,
        const FinishData& lrFinishData);

    // Whole-object +0x38 (DWARF BrnMusicEffect.h:618). Notify(14) opens/closes it,
    // UpdateParams ticks it, ProcessUpdate hands its frequency to mEATraxStream.
    JumpHpf mJumpHpf;

    MusicStream mSecondaryStream;
    MusicStream mEATraxStream;
    MusicStream mMusicStreamMenu;
    MusicStream mJunkyardStream;
    EaTraxData mEaTraxData;

    // ---- X360 MusicEffect tail (+0x210 .. +0x246) ------------------------------
    FinishData mFinishData;      // +0x214, populated by the event-results message
    CgsSound::Playback::Name mCarUnlockName;   // +0x21C  message 28's ContentSpec (DWARF BrnMusicEffect.h:349)
    CgsSound::Playback::Name mMenuStreamName;  // +0x220  message 13's ContentSpec (DWARF BrnMusicEffect.h:352)
    s32  meMusicType;            // +0x224
    s32  mePrevMusicType;        // adjusted +0x228
    Streaming::StreamingStateManager* mpStreamingStateManager; // adjusted +0x22C
    MixerControl* mpMixerControl; // adjusted +0x230
    s32  mePendingMusicType;     // +0x234  one-shot type pushed by Notify (5/11/12)
    s32  meJunkyardAmbience;     // +0x238  message 40
    f32  mfLastVideoVolume; // adjusted +0x23C
    s32  miPicParadiseMusic;     // +0x240  index into KA_CLASSICAL_MUSIC_DATA
    bool mbHoldVolumes;          // +0x244  message 15 -- ProcessUpdate's early-out
    bool mbMenuStreamIsVideo;    // +0x245  message 13 payload +4
    bool mbMenuStreamOverCustom; // +0x246  message 13 payload +5
    s32  meLanguage;             // +0x248  message 33 -> SpeechEffect::GetLanguage(payload);
                                 //         read by GetStreamFromVideoName (@0x826BBA30 `lwz r4,0x24C(r30)`
                                 //         off the MusicEffect-4 base == this+0x248)
};

} // namespace Logic
} // namespace BrnSound

#endif
