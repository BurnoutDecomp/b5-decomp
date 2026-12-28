#ifndef BRN_SOUND_LOGIC_BRN_MUSIC_EFFECT_H
#define BRN_SOUND_LOGIC_BRN_MUSIC_EFFECT_H

#include "types.hpp"
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameSource/Gui/Events/BrnGuiEventAudioTrax.h"   // GuiEventAudioTraxPlayOrder
#include "GameSource/Sound/Module/LogicModule/BrnEffectObject.h"
#include "GameSource/Sound/Streaming/BrnIStreamUser.h"
#include "GameSource/Sound/BrnMixerData.h"                    // BrnSound::EMusicType
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"     // RootInputBuffer::GameModeOutputInterface
#include "GameSource/AttribSys/Enums/eLanguage.h"

namespace BrnGameState { namespace GameStateModuleIO { struct GameModeOutputInterface; } }

namespace BrnSound
{
namespace Module { struct SoundLogicModule; }
namespace Logic
{
extern bool KB_MUSIC_MUTE;
namespace Streaming { class StreamingStateManager; }
struct MixerControl;   // BrnMixerControl.h -- the +0x230 controller (effect id 0)

class MusicStream : public Streaming::IStreamUser
{
public:
    enum eMusicState
    {
        E_MUSIC_STATE_NOT_PLAYING = 0,
        E_MUSIC_STATE_PLAYING = 1,
        E_MUSIC_STATE_START_FADE_OUT = 2,
        E_MUSIC_STATE_FADING_OUT = 3,
        E_MUSIC_STATE_FADING_TO_PAUSE = 4
    };

    // DWARF BrnMusicEffect.h:870, header-inline (HUDEffect::HUDEffect 0x826E1B78..0x826E1BAC, MusicEffect::MusicEffect).
    void Construct()
    {
        meMusicState = E_MUSIC_STATE_NOT_PLAYING;
        mfTimeThroughFade = 0.0f;
        mfFadeTime = 0.0f;
        mfStreamVolume = 0.0f;
        mfStreamHighPassFreq = 0.0f;
        mfStreamLowPassFreq = 96000.0f /* 0x820AA8F0 */;
        muPriority = 0;
        mbStreamPaused = false;
        mbInternalPause = false;
        mbSongQueued = false;
        mu8QueuedOutputSlot = 0;
        mu8OutputSlot = 0;
        meVoiceWrapperUpdateStage.Flush(CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_IDLE);
    }
    // DWARF BrnMusicEffect.h:901, header-inline (ARTIST has no out-of-line copy: every caller expands it, e.g.
    // HUDEffect::Attach 0x8269C484..0x8269C4F8 and MusicEffect::Attach 0x8269CC60): the stream stopped and
    // silent, the low-pass fully open, then the voice-stage pair cleared.
    bool Prepare(u32 auPriority)
    {
        meMusicState = E_MUSIC_STATE_NOT_PLAYING;
        mfTimeThroughFade = 0.0f;
        mfFadeTime = 0.0f;
        mfStreamVolume = 0.0f;
        mfStreamHighPassFreq = 0.0f;
        mfStreamLowPassFreq = 96000.0f /* 0x820AA8F0 */;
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
    void Update(Streaming::StreamingStateManager* apStreamingManager, f32 afDeltaTime);
    void SetSongQueued(bool abSongQueued);
    u8 GetOutputSlot() const { return mu8OutputSlot; }
    void SetPriority(u32 auPriority) { muPriority = auPriority; }
    void SetVolume(f32 afVolume) { mfStreamVolume = afVolume; }
    void SetHighPassFreq(f32 afFrequency) { mfStreamHighPassFreq = afFrequency; }
    void SetLowPassFreq(f32 afFrequency) { mfStreamLowPassFreq = afFrequency; }

    // DWARF BrnMusicEffect.h:932.
    bool IsPlaying() const
    {
        bool lbResult = meMusicState == E_MUSIC_STATE_PLAYING || meMusicState == E_MUSIC_STATE_FADING_TO_PAUSE || mbSongQueued;
        return lbResult;
    }
    // DWARF BrnMusicEffect.h:952. ProcessUpdate 0x826F6D70 tests the pair in this order.
    bool IsPaused() const { return mbStreamPaused || mbInternalPause; }
    void SetPaused(bool lbPaused) { mbStreamPaused = lbPaused; }   // h:988

    // DWARF BrnMusicEffect.cpp:356 / :384 / :408. ARTIST has no out-of-line copy of the three: every caller expands them
    // (e.g. MusicEffect::UpdateParams 0x826FE5C8). FadeFromPause reads no parameter (PS3 0x824A14).
    void FadeOut(f32 lfFadeTime)
    {
        if (meMusicState == E_MUSIC_STATE_PLAYING || meMusicState == E_MUSIC_STATE_START_FADE_OUT ||
            meMusicState == E_MUSIC_STATE_FADING_OUT || meMusicState == E_MUSIC_STATE_FADING_TO_PAUSE)
        {
            meMusicState = E_MUSIC_STATE_START_FADE_OUT;   // PS3 :363 / :364
            mfFadeTime = lfFadeTime;
        }
        mbSongQueued = false;
    }
    // A switch: with an if over the two states UpdateParams keeps one operand order the other way (0x826FF294). The
    // stores follow the PS3's lines :389 / :390 / :391.
    void FadeToPause(f32 lfFadeTime)
    {
        switch (meMusicState)
        {
        case E_MUSIC_STATE_PLAYING:
        case E_MUSIC_STATE_FADING_TO_PAUSE:
            meMusicState = E_MUSIC_STATE_FADING_TO_PAUSE;
            mfTimeThroughFade = 0.0f;
            mfFadeTime = lfFadeTime;
            break;
        default:
            break;
        }
    }
    void FadeFromPause(f32 lfFadeTime)
    {
        mbInternalPause = false;
    }

    const CgsSound::Logic::VoiceWrapper::CreateParams& GetCreateParams() const ;
    void UpdateVoiceParams(CgsSound::Logic::VoiceWrapper& arVoice,
                           f32 afGain, f32 afElapsedTime) ;
    void StreamStopped() ;

    // DWARF BrnMusicEffect.h:63 `DataPoint<VoiceWrapper::E_UPDATE_STAGE> meVoiceWrapperUpdateStage` (public): current at +0x04,
    // previous at +0x08 (UpdateParams 0x826FF694 posts on its change to PLAYING). Prepare flushes it through the DataPoint member, which is what makes ARTIST's
    // inlined Prepare address every field through the stream's own pointer (0x8269CD44..0x8269CE20, HUDEffect::Attach 0x8269C49C).
    CgsSound::Utils::DataPoint<CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE> meVoiceWrapperUpdateStage;
private:
    CgsSound::Logic::VoiceWrapper::CreateParams mParams;   // +0x0C
    eMusicState meMusicState;
    f32 mfTimeThroughFade;
    f32 mfFadeTime;
    f32 mfStreamVolume;
    f32 mfStreamHighPassFreq;
    f32 mfStreamLowPassFreq;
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
    //   @0x8269CE48 (state 1, start 230 Hz, current 0); MusicEffect's constructor stores nothing here.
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

        void Construct()   // h:519
        {
            mAvailableInEventSongs.Construct();
            mAvailableInFreeBurnSongs.Construct();
            mRemainingSongs.Construct();
            mPreviewTrack.Flush(-1);
            miSongIndex = -1;
            mpLogicModule = 0;
            mePlayOrder = PlayOrderMessage::E_TRAX_PLAY_ORDER_MODE_SEQUENTIAL;
            mbPendingChange = false;
            mbPlayFromEATraxSlider = false;
        }
        bool Prepare(Module::SoundLogicModule* apLogicModule);

        // X360 0x8269D5E8, DWARF BrnMusicEffect.h:537 `int32_t SelectSong(int32_t, EMusicType) const`. Return the
        // index of the next song to play out of [0, liTotalSongs), or -1 when no song is both still "remaining"
        // and enabled for this music type. leCurrentMusicType picks which enabled-song mask is used.
        s32 SelectSong(s32 liTotalSongs, EMusicType leCurrentMusicType) const;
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
    EMusicType GetMusicType(const Module::Io::RootInputBuffer::GameModeOutputInterface* lpGameModeInterface) const;   // DWARF BrnMusicEffect.cpp:1309
    // DWARF BrnMusicEffect.cpp:1669, inlined in UpdateParams (ARTIST 0x826FE7D4..0x826FE7DC).
    void UpdatePause(bool lbPaused);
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
        void Construct()   // h:379
        {
            miRank = 0;
            mbValid = false;
        }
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
    CgsSound::Utils::DataPoint<EMusicType> mMusicType;         // +0x228  h:630
    Streaming::StreamingStateManager* mpStreamingStateManager; // +0x230  h:631
    const MixerControl* mpMixerControl;                        // +0x234  h:632
    EMusicType meSpecialCaseMusic;                             // +0x238  h:633, pushed by Notify
    EJunkyardAmbience meJunkyardAmbience;                      // +0x23C  h:634, message 40
    f32  mfLastVideoVolume;                                    // +0x240  h:635
    s32  miPicParadiseMusic;                                   // +0x244  h:636, index into KA_CLASSICAL_MUSIC_DATA
    bool mbHoldVolumes;                                        // +0x248  h:638, message 15
    bool mbRewardCreditsMusic;                                 // +0x249  h:639, message 13
    bool mbOverrideCustomSoundtracks;                          // +0x24A  h:640, message 13
    AttribSys::Enums::eLanguage::eLanguage meLanguage;         // +0x24C  h:642, message 33
};

} // namespace Logic
} // namespace BrnSound

#endif
