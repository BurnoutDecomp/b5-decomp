#include "GameSource/Sound/Global/BrnMusicEffect.h"
#include "GameSource/Sound/Global/BrnCameraControl.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"
#include "GameSource/Sound/Streaming/BrnStreamingStateManager.h"
#include "GameSource/Sound/Global/BrnMixerControl.h"   // mpMixerControl (the +0x230 controller)
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"
#include "GameSource/Sound/Module/LogicModule/BrnMessageData.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameSource/GameState/BrnGameActions.h"
#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::IsZero (DWARF JumpHpf::Prepare / Release)
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // ARTIST assert locations
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameSource/AttribSys/Generated/classes/songlist.h"
#include "GameSource/AttribSys/Generated/classes/song.h"
#include "GameSource/AttribSys/Generated/classes/streammappings.h"               // GetStreamFromVideoName
#include "GameSource/AttribSys/Generated/classes/languagestreamconfiguration.h"  // GetStreamFromVideoName
#include "GameSource/Sound/Global/BrnSpeechEffect.h"                              // SpeechEffect::GetLanguage (message 33)
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"  // the JumpHpf crash gate
#include "GameSource/Gui/Events/BrnGuiEventAudioTrax.h"   // BrnGui::GuiEATraxNewTrackEvent (GUI event 502)
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"           // BrnGui::GuiVideoVolumeEvent (GUI event 513)
#include <xmp.h>   // XMPTitleHasPlaybackControl (IsCustomSoundtrackActive)
#include <cmath>   // powf (JumpHpf::Update's exponential sweep, sub_82C09970)

#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#define CGS_ARTIST_CGSSTRINGUTILS_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Core/CgsStringUtils.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Global/BrnMusicEffect.cpp"
// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_MUSICEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Global/BrnMusicEffect.cpp"

namespace BrnSound
{
namespace Logic
{

// ARTIST82FFB8D2 / 82F2CE60..78, DecFIGS BrnMusicEffect.cpp:21..39.
// These are mutable shared menu cells, read when sending parameters or starting
// a jump-filter transition. The rest frequency remains an original constant.
bool KB_MUSIC_MUTE = false;
f32 KF_MUSIC_HIGH_PASS_ORDER = 4.0f;
f32 KF_MUSIC_LOW_PASS_ORDER = 4.0f;
f32 KF_MUSIC_HIGH_PASS_Q = 0.95f;
f32 KF_MUSIC_LOW_PASS_Q = 0.99f;
f32 KF_JUMP_HPF_OPEN_FREQUENCY = 2000.0f;
f32 KF_JUMP_HPF_OPEN_TIME = 3.0f;
f32 KF_JUMP_HPF_CLOSE_TIME = 1.0f;

// DWARF BrnMusicEffect.cpp:60 `const Name K_INTRO_MOVIE_NAME` (internal linkage, no extern): ARTIST's startup initialiser 0x82C62E50
// stores MakeHash("intro") (string 0x8205C444) in dword_830080AC.
const CgsSound::Playback::Name K_INTRO_MOVIE_NAME("intro");

// DWARF BrnMusicEffect.cpp:65 `const float32_t KF_JUMPHPF_OPENING_FREQ` (value not in the PS3 dump). ARTIST's
// .rdata holds 230.0 at 0x820AA558, in declaration order after the 300.0 of KF_MIN_LPF_FREQ (:62) and before
// KAPC_RACE_END_NAMES (:79, 0x820AA560); JumpHpf::Construct / Prepare / Release read it as the rest frequency.
// Notify(14) opens towards KF_JUMP_HPF_OPEN_FREQUENCY (2 kHz) over 3 s; Notify(14, closed) / a crash closes
// back to it over 1 s.
const f32 KF_JUMPHPF_OPENING_FREQ = 230.0f;

namespace
{
    // K_NULL_NAME is 0 (CgsCommon.h: "not a recon'd standalone ctor TU -- K_NULL_NAME
    // semantics are 0"). The X360 reads it out of dword_830082A8.
    const u32 KU_NULL_NAME = 0u;

    // X360 MusicEffect.cpp KI_NUM_PICTURE_PARADISE_NAMES == 22, asserted at
    // UpdateParams @0x826FE5C8 ("miPicParadiseMusic < KI_NUM_PICTURE_PARADISE_NAMES").
    const s32 KI_NUM_PICTURE_PARADISE_NAMES = 22;

    // X360 KA_CLASSICAL_MUSIC_DATA @0x820AA560, 22 records of
    // { const char* mpcStream; const char* mpcComposerTextId; const char* mpcWorkTextId; }
    // read out of the ARTIST image (tools/re/x360rd.py 820AA560, stride 12).
    struct ClassicalMusicData
    {
        const char* mpcStream;
        const char* mpcComposerTextId;
        const char* mpcWorkTextId;
    };
    const ClassicalMusicData KA_CLASSICAL_MUSIC_DATA[KI_NUM_PICTURE_PARADISE_NAMES] =
    {
        { "PicParadise01", "COMP_BACH",        "WORK_BACH_AIR" },
        { "PicParadise15", "COMP_BOCCHERINI",  "WORK_BOCCHERINI_MINUET" },
        { "PicParadise08", "COMP_MOZART",      "WORK_MOZART_EINEKLEINENACHTMUSIC" },
        { "PicParadise09", "COMP_DELIBES",     "WORK_DELIBES_FLOWERDUET" },
        { "PicParadise02", "COMP_GOUNOD",      "WORK_GOUNOD_AVEMARIA" },
        { "PicParadise21", "COMP_TCHAIKOVSKY", "WORK_TCHAIKOVSKY_NUTCRACKER" },
        { "PicParadise03", "COMP_SAINTSAENS",  "WORK_SAINTSAENS_AQUARIUM" },
        { "PicParadise12", "COMP_MOZART",      "WORK_MOZART_HORNCONCERTO4" },
        { "PicParadise18", "COMP_TCHAIKOVSKY", "WORK_TCHAIKOVSKY_SLEEPINGBEAUTY" },
        { "PicParadise11", "COMP_VERDI",       "WORK_VERDI_HEBREW" },
        { "PicParadise19", "COMP_DVORAK",      "WORK_DVORAK_SYMPHONY9" },
        { "PicParadise05", "COMP_DEBUSSY",     "WORK_DEBUSSY_CLAIRDELUNE" },
        { "PicParadise16", "COMP_BEETHOVEN",   "WORK_BEETHOVEN_MOONLIGHT" },
        { "PicParadise17", "COMP_MOZART",      "WORK_MOZART_PIANOCONCERTO" },
        { "PicParadise24", "COMP_HANDEL",      "WORK_HANDEL_WATERMUSIC1" },
        { "PicParadise04", "COMP_SAINTSAENS",  "WORK_SAINTSAENS_SWAN" },
        { "PicParadise10", "COMP_BIZET",       "WORK_BIZET_CARMEN" },
        { "PicParadise13", "COMP_MOZART",      "WORK_MOZART_HORNCONCERTO3" },
        { "PicParadise23", "COMP_VERDI",       "WORK_VERDI_AIDA" },
        { "PicParadise25", "COMP_HANDEL",      "WORK_HANDEL_WATERMUSIC2" },
        { "PicParadise06", "COMP_VIVALDI",     "WORK_VIVALDI_SPRING" },
        { "PicParadise14", "COMP_BRAHMS",      "WORK_BRAHMS_HUNGARIANDANCE" },
    };

    // X360 off_82F2CE7C, indexed 1..4 by the event-end result rank (index 0 is the
    // "INVALID_ASSET" guard entry the console never selects: UpdateParams takes this
    // table only when `result > 0 && result <= 4`).
    const char* const KA_EVENT_END_RANK_NAMES[6] =
    {
        "INVALID_ASSET",
        "00Race_End_RANK_01", "00Race_End_RANK_02",
        "00Race_End_RANK_03", "00Race_End_RANK_04", "00Race_End_RANK_05"
    };

    u32 guMusicDiagMessages = 0;
    const u32 KU_MUSIC_DIAG_MESSAGE_CAP = 400;

    // [DIAG] NOT IN THE X360 BINARY -- POSITIVE CONTROL for the music chain
    // (BRN_MUSIC_FORCE_TYPE=<n>, default OFF/-1). It overrides ONLY the value
    // GetMusicType computes from the game-mode interface, so the rest of the chain
    // (playlist masks -> SelectSong -> songlist/song attrib -> MusicStream::Queue ->
    // StreamingStateManager) runs for real. It exists because the game side never
    // publishes the GameModeOutputInterface (GameStateModuleIO::OutputBuffer's
    // mGameModeOutputInterfaceStorage @ console +176344 has NO writer in this tree --
    // ModeManager::PreWorldUpdate's publish is PARKED at
    // BrnModeManager_WorldTick.cpp:719), so the interface reads mode 0 / state 0 for
    // the whole run and the music type can never leave 2. Named for what it does: it
    // forces the TYPE, and nothing else.

    // [DIAG] NOT IN THE X360 BINARY. std::printf does NOT reach BrnGame.log on this
    // build; CgsDev::Log::WriteToLog is the sink the harness reads (the same one the
    // committed [lionfx] witness uses).

}

// ---------------------------------------------------------------------------------
// EaTraxData
// ---------------------------------------------------------------------------------

MusicEffect::EaTraxData::EaTraxData()
    : miPreviewSong(-1), miPreviousPreviewSong(-1), miSongIndex(-1),
      mpLogicModule(0), mePlayOrder(PlayOrderMessage::E_TRAX_PLAY_ORDER_MODE_SEQUENTIAL),
      mbPendingChange(false), mbPlayFromEATraxSlider(false)
{
    mAvailableInEventSongs.Construct();
    mAvailableInFreeBurnSongs.Construct();
    mRemainingSongs.Construct();
}

// X360 0x82697538. The assert names BrnMusicEffect.h:720 (the original defines Prepare among the
// header's inline bodies; ARTIST keeps an out-of-line copy, called by MusicEffect::Attach). It
// clears the two enabled-song masks only (DWARF BrnSoundUnity: two FastBitArray<128>::UnSetAll),
// leaves mRemainingSongs alone, and clears mbPendingChange last (0x826975AC).
bool MusicEffect::EaTraxData::Prepare(Module::SoundLogicModule* apLogicModule)
{
    CGS_ASSERT_AT(apLogicModule != 0, "lpLogicModule",
        "..\\..\\..\\GameSource\\Sound/Global/BrnMusicEffect.h", 720 /* ARTIST 0x82697564 */);
    mAvailableInEventSongs.UnSetAll();
    mAvailableInFreeBurnSongs.UnSetAll();
    miPreviewSong = -1;
    miPreviousPreviewSong = -1;
    miSongIndex = -1;
    mpLogicModule = apLogicModule;
    mePlayOrder = PlayOrderMessage::E_TRAX_PLAY_ORDER_MODE_SEQUENTIAL;
    mbPendingChange = false;
    return true;
}

// X360 0x8269D5E8. DWARF BrnMusicEffect.cpp:1789 `SelectSong(int32_t liTotalSongs, EMusicType leCurrentMusicType) const`,
// locals lpAvailableSongs (:1794), lau8AvailableSongs[128] (:1805), luNumAvailableSongs (:1806), liBitIndex (:1809),
// liChosenSong (:1844), liCandidate / lbFound (:1852). Two passes over [0, liTotalSongs): the first collects every song
// that is still remaining AND enabled for this music type; with 0 candidates the caller gets -1 (its cue to refill
// mRemainingSongs and ask again) and with 1 it gets that one. Otherwise the play order decides: shuffle re-collects
// excluding the current song and draws CgsNumeric::Random::RandomInt(0, count - 1) (CgsRandom.h:320/:323 asserts, inlined
// at 0x8269DC1C..0x8269DCC0; no assert of ours stands between the loop and the draw); sequential walks forward from the
// current index.
s32 MusicEffect::EaTraxData::SelectSong(s32 liTotalSongs, s32 leCurrentMusicType) const
{
    const CgsContainers::FastBitArray<128>* lpAvailableSongs =
        (leCurrentMusicType == E_MUSIC_TYPE_EATRAX_FREEBURN) ? &mAvailableInFreeBurnSongs
                                                             : &mAvailableInEventSongs;

    u8 lau8AvailableSongs[128];
    u32 luNumAvailableSongs = 0;
    for (s32 liBitIndex = 0; liBitIndex < liTotalSongs; ++liBitIndex)
    {
        if (mRemainingSongs.IsBitSet(static_cast<u32>(liBitIndex)) &&
            lpAvailableSongs->IsBitSet(static_cast<u32>(liBitIndex)))
        {
            lau8AvailableSongs[luNumAvailableSongs++] = static_cast<u8>(liBitIndex);
        }
    }
    if (luNumAvailableSongs == 0)
        return -1;
    if (luNumAvailableSongs == 1)
        return lau8AvailableSongs[0];

    if (mePlayOrder == PlayOrderMessage::E_TRAX_PLAY_ORDER_MODE_RANDOM)
    {
        luNumAvailableSongs = 0;
        for (s32 liBitIndex = 0; liBitIndex < liTotalSongs; ++liBitIndex)
        {
            if (mRemainingSongs.IsBitSet(static_cast<u32>(liBitIndex)) &&
                lpAvailableSongs->IsBitSet(static_cast<u32>(liBitIndex)) &&
                (miSongIndex == -1 || liBitIndex != miSongIndex))
            {
                lau8AvailableSongs[luNumAvailableSongs++] = static_cast<u8>(liBitIndex);
            }
        }
        const s32 liChosenSong = lau8AvailableSongs[
            mpLogicModule->GetRandomGenerator().RandomInt(0, static_cast<s32>(luNumAvailableSongs) - 1)];
        return liChosenSong;
    }

    CGS_ASSERT_AT(PlayOrderMessage::E_TRAX_PLAY_ORDER_MODE_SEQUENTIAL == mePlayOrder,
        "PlayOrderMessage::E_TRAX_PLAY_ORDER_MODE_SEQUENTIAL == mePlayOrder", BRN_MUSICEFFECT_CPP_FILE, 1854);
    s32 liCandidate = miSongIndex;
    bool lbFound = false;
    for (s32 liTry = 0; liTry < liTotalSongs && !lbFound; ++liTry)
    {
        liCandidate = (liCandidate + 1) % liTotalSongs;
        if (mRemainingSongs.IsBitSet(static_cast<u32>(liCandidate)) &&
            lpAvailableSongs->IsBitSet(static_cast<u32>(liCandidate)))
        {
            lbFound = true;
        }
    }
    return liCandidate;
}

// X360 0x8269DF30.
void MusicEffect::EaTraxData::SetCurrentSong(s32 aiSong)
{
    CGS_ASSERT_AT(mRemainingSongs.IsBitSet(static_cast<u32>(aiSong)),
               "mRemainingSongs.IsBitSet( liSong )", BRN_MUSICEFFECT_CPP_FILE, 1889);
    mRemainingSongs.UnSetBit(static_cast<u32>(aiSong));
    miSongIndex = aiSong;
}

// ---------------------------------------------------------------------------------
// MusicEffect
// ---------------------------------------------------------------------------------

MusicEffect::MusicEffect()
    : BrnEffectObject(), mJumpHpf(),
      mSecondaryStream(), mEATraxStream(), mMusicStreamMenu(),
      mJunkyardStream(), mEaTraxData(), mFinishData(),
      mCarUnlockName(static_cast<uintptr_t>(KU_NULL_NAME)), mMenuStreamName(static_cast<uintptr_t>(KU_NULL_NAME)),
      meMusicType(E_MUSIC_TYPE_NONE), mePrevMusicType(E_MUSIC_TYPE_NONE),
      mpStreamingStateManager(0), mpMixerControl(0),
      mePendingMusicType(E_MUSIC_TYPE_NONE),
      meJunkyardAmbience(E_JUNKYARD_AMBIENCE_NONE), mfLastVideoVolume(0.0f),
      miPicParadiseMusic(0),
      mbHoldVolumes(false), mbMenuStreamIsVideo(false), mbMenuStreamOverCustom(false),
      meLanguage(0) {}

MusicEffect::~MusicEffect() {}

// ---------------------------------------------------------------------------
// MusicEffect::JumpHpf -- the exponential high-pass sweep (24 bytes @ MusicEffect+0x34).
// ---------------------------------------------------------------------------

// Inlined in MusicEffect::Attach @0x8269CE10..0x8269CE50:
//   lfs f12, flt_820AA558 (230.0) ; li r9, 1 ; lfs f0, flt_82001CC0 (0.0)
//   stfs f12, 0x38(r30) ; stfs f0, 0x40(r30) ; stw r9, 0x34(r30) ; stfs f0, 0x44(r30) ; stfs f0, 0x48(r30)
// (the sweep's time-through and total time are cleared too; the gain at +0x3C is not stored).
void MusicEffect::JumpHpf::Construct()
{
    mfStartFrequency   = KF_JUMPHPF_OPENING_FREQ;
    mfCurrentFrequency = 0.0f;
    meState            = E_JUMPHPFSTATE_CONSTRUCTED;
    mfTimeThrough      = 0.0f;
    mfTime             = 0.0f;
}

// @0x82687480 (export hole; ppcdis). assert(lfTargetFrequency > 0.0f) :0x79D, then
//   CONSTRUCTED / IDLE : mfCurrentFrequency = 230.0 (flt_820AA558)      ; fall into
//   CLOSING            : mfStartFrequency = mfCurrentFrequency;
//                        assert(!RwMathFPU::IsZero(mfStartFrequency)) :0x7AB;
//                        mfFrequencyGain = lfTargetFrequency / mfStartFrequency;
//                        mfTime = afTime; mfTimeThrough = 0; meState = OPENING
//   OPENING / OPEN     : nothing
//   default            : assert("Unhandled state ") :0x7BF
// Every arm returns true.
bool MusicEffect::JumpHpf::Prepare(f32 afTargetFrequency, f32 afTime)
{
    CGS_ASSERT_AT(afTargetFrequency > 0.0f, "lfTargetFrequency > 0.0f", BRN_MUSICEFFECT_CPP_FILE, 1949);
    switch (meState)
    {
    case E_JUMPHPFSTATE_CONSTRUCTED:
    case E_JUMPHPFSTATE_IDLE:
        mfCurrentFrequency = KF_JUMPHPF_OPENING_FREQ;
        // fall through
    case E_JUMPHPFSTATE_CLOSING:
        mfStartFrequency = mfCurrentFrequency;
        CGS_ASSERT_AT(!rw::math::fpu::IsZero(mfStartFrequency), "!RwMathFPU::IsZero(mfStartFrequency)", BRN_MUSICEFFECT_CPP_FILE, 1963);
        mfFrequencyGain = afTargetFrequency / mfStartFrequency;
        mfTime          = afTime;
        mfTimeThrough   = 0.0f;
        meState         = E_JUMPHPFSTATE_OPENING;
        break;
    case E_JUMPHPFSTATE_OPENING:
    case E_JUMPHPFSTATE_OPEN:
        break;
    default:
        CGS_FAIL_STREAM_AT("Unhandled state " << meState << "\n", BRN_MUSICEFFECT_CPP_FILE, 1983);
        break;
    }
    return true;
}

// @0x82687648.
//   CONSTRUCTED / IDLE / CLOSING : nothing
//   OPENING / OPEN               : mfStartFrequency = mfCurrentFrequency;
//                                  assert(!RwMathFPU::IsZero(mfStartFrequency)) :2021;
//                                  mfFrequencyGain = 230.0 / mfStartFrequency;
//                                  mfTime = afTime; mfTimeThrough = 0; meState = CLOSING
//   default                      : assert("Unhandled state ") :2034
// Every arm returns true.
bool MusicEffect::JumpHpf::Release(f32 afTime)
{
    switch (meState)
    {
    case E_JUMPHPFSTATE_CONSTRUCTED:
    case E_JUMPHPFSTATE_IDLE:
    case E_JUMPHPFSTATE_CLOSING:
        break;
    case E_JUMPHPFSTATE_OPENING:
    case E_JUMPHPFSTATE_OPEN:
        mfStartFrequency = mfCurrentFrequency;
        CGS_ASSERT_AT(!rw::math::fpu::IsZero(mfStartFrequency), "!RwMathFPU::IsZero(mfStartFrequency)", BRN_MUSICEFFECT_CPP_FILE, 2021);
        mfFrequencyGain = KF_JUMPHPF_OPENING_FREQ / mfStartFrequency;
        mfTime          = afTime;
        mfTimeThrough   = 0.0f;
        meState         = E_JUMPHPFSTATE_CLOSING;
        break;
    default:
        CGS_FAIL_STREAM_AT("Unhandled state " << meState << "\n", BRN_MUSICEFFECT_CPP_FILE, 2034);
        break;
    }
    return true;
}

// @0x826877E0.
//   CONSTRUCTED / IDLE / OPEN : nothing
//   OPENING / CLOSING         : mfTimeThrough += dt;
//       if (mfTimeThrough >= mfTime) { mfCurrentFrequency = mfFrequencyGain * mfStartFrequency;
//                                      meState = (OPENING ? OPEN : IDLE); }
//       else mfCurrentFrequency = mfStartFrequency * powf(mfFrequencyGain, mfTimeThrough / mfTime)
//   default                   : assert("Unhandled state ") :2097
void MusicEffect::JumpHpf::Update(f32 afDeltaTime)
{
    switch (meState)
    {
    case E_JUMPHPFSTATE_CONSTRUCTED:
    case E_JUMPHPFSTATE_IDLE:
    case E_JUMPHPFSTATE_OPEN:
        break;
    case E_JUMPHPFSTATE_OPENING:
    case E_JUMPHPFSTATE_CLOSING:
        mfTimeThrough += afDeltaTime;
        if (mfTimeThrough < mfTime)
        {
            // DWARF lfNormalisedTime (BrnMusicEffect.cpp:2061); ARTIST's pow call is 0x82C09970 + frsp.
            const f32 lfNormalisedTime = mfTimeThrough / mfTime;
            mfCurrentFrequency = mfStartFrequency * powf(mfFrequencyGain, lfNormalisedTime);
        }
        else
        {
            mfCurrentFrequency = mfFrequencyGain * mfStartFrequency;
            if (meState == E_JUMPHPFSTATE_OPENING)
            {
                meState = E_JUMPHPFSTATE_OPEN;
            }
            else
            {
                meState = E_JUMPHPFSTATE_IDLE;
            }
        }
        break;
    default:
        CGS_FAIL_STREAM_AT("Unhandled state " << meState << "\n", BRN_MUSICEFFECT_CPP_FILE, 2097);
        break;
    }
}

CgsSound::Logic::EffectObject* MusicEffect::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) MusicEffect();
    else
        return new (sTypeInfo.typeName, true) MusicEffect();
}

// ARTIST 0x82F2F8AC: {0x20, "MusicEffect", BrnEffectObject, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> MusicEffect::sTypeInfo(
    32, "MusicEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &MusicEffect::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* MusicEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* MusicEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* MusicEffect::GetTypeName() const {
    return sTypeInfo.typeName;
}


// DWARF BrnMusicEffect.h:409, ARTIST 0x82687408: the dashboard music player has playback control unless the title does,
// i.e. a custom soundtrack is active when XMPTitleHasPlaybackControl reports the title has none. The XMP call is
// asserted ERROR_SUCCESS (the assert text names the local `lTitleHasPlaybackControl`, line 566).
bool MusicEffect::IsCustomSoundtrackActive()
{
    // ARTIST 0x82687418 and 0x82687454..0x82687468 keep the boolean
    // title-control flag alongside the XMP call's BOOL result.
    bool lbTitleHasPlaybackControl = true;
    BOOL lTitleHasPlaybackControl = TRUE;
    CGS_ASSERT_AT(XMPTitleHasPlaybackControl(&lTitleHasPlaybackControl) == ERROR_SUCCESS,
        "XMPTitleHasPlaybackControl( &lTitleHasPlaybackControl ) == ERROR_SUCCESS", BRN_MUSICEFFECT_CPP_FILE, 566);
    if (lTitleHasPlaybackControl == FALSE)
        lbTitleHasPlaybackControl = false;
    return !lbTitleHasPlaybackControl;
}

// X360 0x82685D38: `return (a2 == 0) - 1;`
s32 MusicEffect::GetController(s32 aiIndex)
{
    return aiIndex == 0 ? 0 : -1;
}

// X360 0x826873A0:
//   if ( (*(a2 + 20) & 0x7F0) != 0 ) assert("Unexpected control.", BrnMusicEffect.cpp:483);
//   else                             result[140] = a2 - 4;      // this+0x230
// `(*(ctrl + 20) & 0x7F0) != 0` is GetEffectID() != 0 (the id field is bits [10:4] of
// the packed effect id -- the same extraction DMixIO::GetSFX_ID uses), so the console
// accepts exactly the effect-control whose id is 0: MixerControl (ClassTypeInfo
// ObjectID 0). The `- 4` is the primary-base adjustment of the EffectBase sub-object
// pointer, expressed here as the ordinary derived cast.
void MusicEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x826873A0: no null test; a switch whose default asserts (cpp:483).
    switch (apController->GetEffectID())
    {
    case 0:
        mpMixerControl = static_cast<MixerControl*>(apController);
        break;
    default:
        CGS_FAIL_AT("Unexpected control.", BRN_MUSICEFFECT_CPP_FILE, 483);
        break;
    }
}

// DWARF BrnMusicEffect.cpp:501..:544 (no locals). ARTIST 0x8269CC60 has no early return: the two asserts (:514 / :515) fall
// through, the request-priority Prepares run in the PS3 order (:522 the EA Trax stream, :523 the secondary one, :524 the menu
// stream, :525 the junkyard one), the two names are copies of K_NULL_NAME (0x830082A8), and the tail stores are PS3 :526..:541
// (EaTraxData::Prepare sits inside its own assert, :520; JumpHpf::Construct is inlined).
bool MusicEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;
    mpStreamingStateManager = static_cast<Streaming::StreamingStateManager*>(
        GetBrnLogicModule()->GetEnvironment().GetStateManager(6));
    CGS_ASSERT_AT(mpStreamingStateManager != 0, "mpStreamingStateManager", BRN_MUSICEFFECT_CPP_FILE, 514);
    CGS_ASSERT_AT(mpMixerControl != 0, "mpMixerControl", BRN_MUSICEFFECT_CPP_FILE, 515);
    mePendingMusicType = E_MUSIC_TYPE_NONE;
    meJunkyardAmbience = E_JUNKYARD_AMBIENCE_NONE;
    CGS_ASSERT_AT(mEaTraxData.Prepare(GetBrnLogicModule()), "mEaTraxData.Prepare( GetBrnLogicModule() )",
                  BRN_MUSICEFFECT_CPP_FILE, 520);
    // Request priorities as the console's inlined Prepares seed them (@0x8269CC60:
    // `stw 5,0xA0 / stw 5,0x100 / stw 5,0x160 / stw 0,0x1C0`): 5, 5, 5, junkyard 0.
    mEATraxStream.Prepare(5);
    mSecondaryStream.Prepare(5);
    mMusicStreamMenu.Prepare(5);
    mJunkyardStream.Prepare(0);
    mCarUnlockName = CgsSound::Playback::K_NULL_NAME;
    mMenuStreamName = CgsSound::Playback::K_NULL_NAME;
    meMusicType = E_MUSIC_TYPE_NONE;
    mePrevMusicType = E_MUSIC_TYPE_NONE;
    miPicParadiseMusic = 0;
    mbHoldVolumes = false;
    // X360 0x8269CE48..0x8269CE50 (inlined JumpHpf::Construct): state CONSTRUCTED,
    // start frequency flt_820AA558 = 230 Hz, current frequency flt_82001CC0 = 0.
    mJumpHpf.Construct();
    meLanguage = 0;
    mbMenuStreamIsVideo = false;
    mbMenuStreamOverCustom = false;
    return true;
}

// ARTIST 0x826F6FA0: the base detach's result, normalised (`cntlzw ; xori 1`); PS3 folds the base's body into :989..:997.
bool MusicEffect::Detach()
{
    if (!BrnEffectObject::Detach())
        return false;
    return true;
}

// DWARF BrnMusicEffect.cpp:1015..:1024 (locals lLanguageStreamRefSpec :1015, lLanguageStream :1018, luContentSpec :1024).
// ARTIST 0x826BB9B0 returns the Name through a hidden pointer (r3), takes the video name by value (r5 -> the copy at 0x50(r1)
// that GetSpeechMapping reads): a name other than K_INTRO_MOVIE_NAME (BrnMusicEffect.cpp:60, the dynamically initialised
// dword_830080AC) comes back unchanged; so does one with no stream mapping or with no content spec for meLanguage. The
// language stream is the generated class's default instance re-pointed with ChangeWithDefault (0x8280D258), not a
// RefSpec-constructed copy.
CgsSound::Playback::Name MusicEffect::GetStreamFromVideoName(CgsSound::Playback::Name lVideoName)
{
    if (lVideoName == K_INTRO_MOVIE_NAME)
    {
        Attrib::RefSpec lLanguageStreamRefSpec;
        if (SpeechEffect::GetSpeechMapping(GetBrnLogicModule(), lVideoName, lLanguageStreamRefSpec))
        {
            Attrib::Gen::languagestreamconfiguration lLanguageStream;
            lLanguageStream.ChangeWithDefault(lLanguageStreamRefSpec);
            CGS_ASSERT_AT(lLanguageStream.IsValid(), "lLanguageStream.IsValid()", BRN_MUSICEFFECT_CPP_FILE, 1021);
            CGS_ASSERT_AT(lLanguageStream.Num_ContentSpecs() == AttribSys::Enums::eLanguage::Count,
                "lLanguageStream.Num_ContentSpecs() == AttribSys::Enums::eLanguage::Count", BRN_MUSICEFFECT_CPP_FILE, 1022);
            const u32 luContentSpec = lLanguageStream.ContentSpecs(static_cast<u32>(meLanguage));
            if (luContentSpec != 0)
                return CgsSound::Playback::Name(static_cast<uintptr_t>(luContentSpec));
        }
    }
    return lVideoName;
}

// X360 0x8269CE70. The picture-paradise camera wins over everything; then any pending
// one-shot type Notify pushed (menu / showtime / car unlocked); then the junkyard
// (which plays its own ambience stream, so the music type is NONE); otherwise the
// running game mode and its phase decide.
s32 MusicEffect::GetMusicType(const void* apGameModeInterface) const
{
    if (CameraControl::GetCameraModeFromLogicModule(
            static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())) ==
        BrnSound::E_CAMERA_MODE_PICTURE_PARADISE)
        return E_MUSIC_TYPE_PICTURE_PARADISE;
    if (mePendingMusicType)
        return mePendingMusicType;
    if (meJunkyardAmbience)
        return E_MUSIC_TYPE_NONE;

    // GameModeOutputInterface +0x08 == the game mode, +0x0C == its phase. Read by the
    // same memcpy-off-mData idiom CollisionStateManager::MapGameModesToBinFlags uses.
    s32 liGameMode = -1;
    s32 liPhase = 0;
    if (apGameModeInterface)
    {
        const u8* lpuBytes = static_cast<const u8*>(apGameModeInterface);
        std::memcpy(&liGameMode, lpuBytes + 8, sizeof(liGameMode));
        std::memcpy(&liPhase, lpuBytes + 12, sizeof(liPhase));
    }

    switch (liGameMode)
    {
    case -1:
    case 15:
        return E_MUSIC_TYPE_EATRAX_FREEBURN;
    case 0:
    case 4:
    case 9:
        if (liPhase == 0)
            return E_MUSIC_TYPE_EVENT_START;
        break;
    case 3:
    case 5:
    case 7:
    case 8:
        if (liPhase == 0 || liPhase == 1)
            return E_MUSIC_TYPE_EVENT_START;
        break;
    case 10:
        break;
    case 2:
        return (liPhase == 3 || liPhase == 4) ? E_MUSIC_TYPE_EVENT_END
                                              : E_MUSIC_TYPE_NONE;
    default:
        return E_MUSIC_TYPE_NONE;
    }
    if (liPhase == 2)
        return E_MUSIC_TYPE_EATRAX_IN_GAME;
    return (liPhase == 3 || liPhase == 4) ? E_MUSIC_TYPE_EVENT_END : E_MUSIC_TYPE_NONE;
}

// X360 0x8269D260.
void MusicEffect::UpdateSongs()
{
    if (!mEaTraxData.mbPendingChange || mEaTraxData.miSongIndex == -1)
    {
        mEaTraxData.mbPendingChange = false;
        return;
    }
    // DWARF's only local is lpAvailableSongs (BrnMusicEffect.cpp:1696), a pointer to the enabled-song set; the song
    // index is read from the member at every use (ARTIST reloads +0x208 after each assert: 0x8269D3D4, 0x8269D4FC).
    if (meMusicType == E_MUSIC_TYPE_EATRAX_IN_GAME ||
        meMusicType == E_MUSIC_TYPE_EATRAX_FREEBURN)
    {
        const EaTraxData::EATraxArrayType* lpAvailableSongs =
            (meMusicType == E_MUSIC_TYPE_EATRAX_FREEBURN)
                ? &mEaTraxData.mAvailableInFreeBurnSongs : &mEaTraxData.mAvailableInEventSongs;
        if (!mEaTraxData.mRemainingSongs.IsBitSet(mEaTraxData.miSongIndex) ||
            !lpAvailableSongs->IsBitSet(mEaTraxData.miSongIndex))
        {
            mEATraxStream.StopAndUnqueue(2.0f);
        }
    }
    mEaTraxData.mRemainingSongs.UnSetBit(mEaTraxData.miSongIndex);
    mEaTraxData.mbPendingChange = false;
}

// ---- UpdatePreviewTrack @0x826F6FD0 ---------------------------------------------
// ⭐ THE EA TRAX MENU'S AUDITION, AND IT WAS A SILENT DROP. The whole chain into this
// function already existed and was bodied -- CrashNavTrax posts GUI event 460,
// SoundLogicModule::ProcessGuiEvents case 460 turns it into sound message 9, and Notify's
// case 9 stores miPreviewSong / miPreviousPreviewSong / mEaTraxData.mbPlayFromEATraxSlider. This is the body
// that turns that stored state into a queued stream, and it had no definition anywhere in
// the tree, so the state was captured every time and then dropped. Pressing RB on the EA
// Trax tab did nothing.
//
// The function is a no-op on every frame except the one where the previewed track CHANGES
// (miPreviousPreviewSong != miPreviewSong), which is why UpdateParams can call it
// unconditionally.
void MusicEffect::UpdatePreviewTrack(bool abCustomSoundtrack)
{
    // ⚠️ THE AUDITION PLAYS ON THE *MENU* STREAM, NOT THE EA TRAX STREAM, and that is
    // asm-pinned rather than inferred. Every stream this body touches is r31+0x110, and
    // MusicEffect::UpdateParams -- which calls this with `mr r3, r30` @0x826FE7EC, i.e. the
    // SAME base -- writes the three mbStreamPaused bytes (+0x59) at r30+0xA9 / 0x109 /
    // 0x1C9, which the committed note at the head of this file already attributes to
    // mSecondaryStream / mEATraxStream / mJunkyardStream. Those put the four stream bases at
    // r30+0x50 / 0xB0 / 0x110 / 0x170, so r31+0x110 is the THIRD one: mMusicStreamMenu.
    // It has to be: previewing on mEATraxStream would fight the in-game playlist for the
    // same slot, and the preview is a front-end audition.
    //
    // A custom soundtrack owns the menu stream unless it is allowed over it: kill any
    // audition and leave. (X360 `if (!a2 || *(r31 + 0x24A)) goto <main>`; r31 is the -4 base
    // this file's other bodies use, so that byte is this+0x246 == mbMenuStreamOverCustom.)
    if (abCustomSoundtrack && !mbMenuStreamOverCustom)
    {
        if (mMusicStreamMenu.IsPlaying())
        {
            mMusicStreamMenu.StopAndUnqueue(0.0f);
            return;
        }
    }

    if (mEaTraxData.miPreviousPreviewSong == mEaTraxData.miPreviewSong)
    {
        return;
    }

    // The previewed track changed: fade the previous one out over a second.
    mMusicStreamMenu.StopAndUnqueue(1.0f);

    const s32 liPreviewSong = mEaTraxData.miPreviewSong;

    // -1 is the menu's "stop previewing" value (CrashNavTrax::PreviewTrack posts it on
    // ACCEPT and on the cancel flow), and a custom soundtrack never auditions.
    if (liPreviewSong != -1 && !abCustomSoundtrack)
    {
        Module::SoundLogicModule* lpModule =
            static_cast<Module::SoundLogicModule*>(mpLogicModule);
        CGS_ASSERT_AT(lpModule, "lpLogicModule", BRN_MUSICEFFECT_CPP_FILE, 1755);

        Attrib::Gen::songlist lSongList(lpModule->GetGlobalData().SongList(), 0);
        Attrib::Gen::song lSong(lSongList.Songs(static_cast<u32>(liPreviewSong)), 0);

        // ARTIST 0x826F7140..0x826F714C hashes the song's stream name unconditionally.
        const u32 luContentSpec = static_cast<u32>(CgsSound::Playback::Name::MakeHash(lSong.Stream()));


        // ⚠️ THE OUTPUT SLOT IS THE PREVIEW FLAG, INVERTED. X360 0x826F7150..0x826F7170
        // reads mEaTraxData.mbPlayFromEATraxSlider, turns it into 0 or -1, clears bit 3 (`rlwinm r11,r11,0,
        // 29,27`) and adds 10 -- i.e. slot 1 when the preview is active and slot 10 when it
        // is not. Slot 1 is the menu-music output the preview is meant to be heard on.
        mMusicStreamMenu.Queue(CgsSound::Playback::Name(static_cast<uintptr_t>(luContentSpec)), mpLogicModule,
                            static_cast<u8>(mEaTraxData.mbPlayFromEATraxSlider ? 1 : 10));

        // [DIAG] NOT IN THE X360 BINARY -- opt-in witness (BRN_MUSIC_DIAG=1) that the EA
        // Trax menu's audition reached the stream, which is the whole point of this body.

        // Tell the GUI what is auditioning: 24 bytes on the module's GuiOut queue as event
        // 502 -- the "now playing" chyron BrnGuiAlwaysAvailableComponentsManager's case 502
        // drives. The payload is the playlist's remaining-songs mask followed by the track
        // index and a set flag (X360 copies this+0x1EC/0x1F4 then stores the index at +0x10
        // and 1 at +0x14).
        // The record type moved to its DWARF-named home (Gui/Events/BrnGuiEventAudioTrax.h)
        // when case 502 was wired up, so producer and consumer share ONE definition. The
        // +0x14 byte was locally called `mbPlaying` here; the DWARF calls it mbPreview, and
        // the consumer settles it -- a set byte means "audition, do not persist to profile".
        // This body only posts from the preview path, so 1 is correct either way.
        BrnGui::GuiEATraxNewTrackEvent lRecord;
        lRecord.mRemainingSongs = mEaTraxData.mRemainingSongs;
        lRecord.miSongIndex     = liPreviewSong;
        lRecord.mbPreview       = 1;

        CgsModule::VariableEventQueue<256, 16>* lpGuiOut =
            (&lpModule->GetPreUpdateOutput().mGuiOutEventQueue);
        lpGuiOut->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lRecord), 502, 24);
    }

    // Latch, so the change is handled exactly once. The console spells it as a swap
    // (`lwz r11,0x200 ; stw r30,0x200 ; stw r11,0x204`) whose net effect is
    // miPreviousPreviewSong = miPreviewSong, because r30 IS miPreviewSong.
    const s32 liOld = mEaTraxData.miPreviewSong;
    mEaTraxData.miPreviewSong         = liPreviewSong;
    mEaTraxData.miPreviousPreviewSong = liOld;
}

// ARTIST 0x8269CFC0 constructs the Name through the hidden result pointer.
const CgsSound::Playback::Name MusicEffect::GetEventStartContentSpec(
    const BrnGameState::GameStateModuleIO::GameModeOutputInterface* lpGameModeInterface)
{
    using namespace BrnGameState::GameStateModuleIO;
    using CgsSound::Playback::Name;

    CGS_ASSERT_AT(lpGameModeInterface, "lpGameModeInterface", BRN_MUSICEFFECT_CPP_FILE, 1455);
    switch (lpGameModeInterface->GetCurrentState()->GetGameModeType())
    {
    case E_MODE_MARKED_MAN:      return Name("marked_man");
    case E_MODE_BURNING_ROUTE:   return Name("car_chal_start");
    case E_MODE_OFFLINE_RACE:
    case E_MODE_PURSUIT:         return Name("RaceStartRolling");
    case E_MODE_ROAD_RAGE:       return Name("RoadRageStart");
    case E_MODE_STUNT_ATTACK:    return Name("StuntStart");
    case E_MODE_ONLINE_RACE:
        CGS_FAIL_AT("online race is a special case", BRN_MUSICEFFECT_CPP_FILE, 1492);
        return Name("RaceStartOnline");
    case E_MODE_FACE_OFF:
    case E_MODE_OFFLINE_SHOWTIME:
    case E_MODE_ELIMINATOR:
    case E_MODE_TRAFFIC_ATTACK:
    case E_MODE_ONLINE_ROAD_RAGE:
    case E_MODE_ONLINE_FUGITIVE:
    case E_MODE_ONLINE_BURNING_HOME_RUN:
    case E_MODE_ONLINE_FREE_BURN:
    case E_MODE_ONLINE_FREE_BURN_LOBBY:
    case E_MODE_ONLINE_SHOWTIME:
    case E_MODE_COUNT:
        return Name("RaceStart0");
    }
    return Name("RaceStart0");
}

// ARTIST 0x8269D0F0 uses FinishData to pick the win or loss family.
const CgsSound::Playback::Name MusicEffect::GetEventEndContentSpec(
    const BrnGameState::GameStateModuleIO::GameModeOutputInterface* lpGameModeInterface,
    const FinishData& lrFinishData)
{
    using namespace BrnGameState::GameStateModuleIO;
    using CgsSound::Playback::Name;

    CGS_ASSERT_AT(lpGameModeInterface, "lpGameModeInterface", BRN_MUSICEFFECT_CPP_FILE, 1533);
    if (lrFinishData.GetWonEvent())
    {
        switch (lpGameModeInterface->GetCurrentState()->GetGameModeType())
        {
        case E_MODE_OFFLINE_RACE:
        case E_MODE_FACE_OFF:
        case E_MODE_OFFLINE_SHOWTIME:
        case E_MODE_PURSUIT:
        case E_MODE_ELIMINATOR:
        case E_MODE_STUNT_ATTACK:
        case E_MODE_MARKED_MAN:
        case E_MODE_TRAFFIC_ATTACK:
        case E_MODE_ONLINE_RACE:
        case E_MODE_ONLINE_ROAD_RAGE:
        case E_MODE_ONLINE_FUGITIVE:
        case E_MODE_ONLINE_BURNING_HOME_RUN:
        case E_MODE_ONLINE_FREE_BURN:
        case E_MODE_ONLINE_FREE_BURN_LOBBY:
        case E_MODE_ONLINE_SHOWTIME:
        case E_MODE_COUNT:
            return Name("Race_Win");
        case E_MODE_BURNING_ROUTE:   return Name("car_chal_win");
        case E_MODE_ROAD_RAGE:       return Name("RR_win");
        }
        return Name("Race_Win");
    }

    switch (lpGameModeInterface->GetCurrentState()->GetGameModeType())
    {
    case E_MODE_ROAD_RAGE:       return Name("RR_lose");
    case E_MODE_OFFLINE_RACE:
    case E_MODE_FACE_OFF:
    case E_MODE_OFFLINE_SHOWTIME:
    case E_MODE_PURSUIT:
    case E_MODE_BURNING_ROUTE:
    case E_MODE_ELIMINATOR:
    case E_MODE_STUNT_ATTACK:
    case E_MODE_MARKED_MAN:
    case E_MODE_TRAFFIC_ATTACK:
    case E_MODE_ONLINE_RACE:
    case E_MODE_ONLINE_ROAD_RAGE:
    case E_MODE_ONLINE_FUGITIVE:
    case E_MODE_ONLINE_BURNING_HOME_RUN:
    case E_MODE_ONLINE_FREE_BURN:
    case E_MODE_ONLINE_FREE_BURN_LOBBY:
    case E_MODE_ONLINE_SHOWTIME:
    case E_MODE_COUNT:
        return Name("Race_Lose");
    }
    return Name("Race_Lose");
}

// X360 0x826FE5C8. The music state machine: compute the type, let the playlist settle,
// then drive the four streams. Was four bare MusicStream::Update() calls before this
// wave, which is why EA Trax never played (no song was ever selected or queued).
void MusicEffect::UpdateParams(f32 afDeltaTime)
{
    const bool lbCustomSoundtrack = IsCustomSoundtrackActive();

    Module::SoundLogicModule* lpModule =
        static_cast<Module::SoundLogicModule*>(mpLogicModule);
    // ARTIST 0x826FE5F4..0x826FE61C / 0x826FE660: each assert falls through, there is no early return.
    CGS_ASSERT_AT(lpModule != 0, "lpLogicModule", BRN_MUSICEFFECT_CPP_FILE, 600);
    Module::Io::LogicInputBuffer* lpInput = lpModule->GetBrnInputStructure();
    CGS_ASSERT(lpInput != 0, "mpBrnLogicInputBuffer");
    const Module::Io::RootInputBuffer::GameModeOutputInterface* lpGameModeInterface = lpInput->GetGameModeInterface();
    CGS_ASSERT_AT(lpGameModeInterface != 0, "lpGameModeInterface", BRN_MUSICEFFECT_CPP_FILE, 603);

    mePrevMusicType = meMusicType;
    meMusicType = GetMusicType(lpGameModeInterface);

    static bool sbFirstUpdateParams = true;

    // X360 0x826FE6D8..0x826FE778: a crash closes the jump filter, then it ticks.
    //   idx = iface+0x2858 (mePlayerActiveRaceCarIndex)
    //   if (idx != -1 && car[idx]+0x77B /*mbIsFatalyCrashing*/) -> Release(CLOSE_TIME)
    //   else if (idx != -1 && car[idx]+0x77A /*mbCrashing*/)     -> Release(CLOSE_TIME)
    //   JumpHpf::Update(dt)
    {
        const BrnSound::Module::Io::RootInputBuffer::VehicleInterface& lrIface = lpInput->GetVehicleInterface();
        const bool lbPlayerCrashing =
            lrIface.IsPlayerCarFatalyCrashing() || lrIface.IsPlayerCarCrashing();
        if (lbPlayerCrashing)
            mJumpHpf.Release(KF_JUMP_HPF_CLOSE_TIME);
        mJumpHpf.Update(afDeltaTime);
    }

    // X360 0x826FE5C8 (`v7[265] = v21; v7[169] = v21; v7[457] = v21;`): the same
    // "streams paused" byte goes into mEATraxStream / mSecondaryStream / mJunkyardStream
    // (+0x59 in each, mbStreamPaused). Its source is the module's dispatch state block
    // at +0x13570 -- see SoundLogicModule::AreMusicStreamsPaused.
    const bool lbStreamsPaused = lpModule->AreMusicStreamsPaused();
    mEATraxStream.SetStreamPaused(lbStreamsPaused);
    mSecondaryStream.SetStreamPaused(lbStreamsPaused);
    mJunkyardStream.SetStreamPaused(lbStreamsPaused);

    UpdateSongs();
    UpdatePreviewTrack(lbCustomSoundtrack);   // X360 `bl 0x826F6FD0` @0x826FE7F0

    switch (meMusicType)
    {
    case E_MUSIC_TYPE_NONE:
        if (mePrevMusicType == E_MUSIC_TYPE_EATRAX_IN_GAME ||
            mePrevMusicType == E_MUSIC_TYPE_EATRAX_FREEBURN)
        {
            mEATraxStream.PauseWithFade(2.0f);
        }
        break;

    case E_MUSIC_TYPE_EATRAX_IN_GAME:
    case E_MUSIC_TYPE_EATRAX_FREEBURN:
        if (lbCustomSoundtrack)
        {
            if (mEATraxStream.IsPlaying())
                mEATraxStream.StopAndUnqueue(0.0f);
            break;
        }
        if (mePrevMusicType != meMusicType)
        {
            // Entering EA Trax: if the song we were on is no longer enabled for the new
            // type, drop it; and coming out of the event-end sting, stop that too.
            const CgsContainers::FastBitArray<128>& lrEnabled =
                (meMusicType == E_MUSIC_TYPE_EATRAX_FREEBURN)
                    ? mEaTraxData.mAvailableInFreeBurnSongs : mEaTraxData.mAvailableInEventSongs;
            if (mEaTraxData.miSongIndex < 0 ||
                !lrEnabled.IsBitSet(static_cast<u32>(mEaTraxData.miSongIndex)))
            {
                mEATraxStream.StopAndUnqueue(2.0f);
            }
            if (mePrevMusicType == E_MUSIC_TYPE_PICTURE_PARADISE)
                mSecondaryStream.StopAndUnqueue(0.1f);
        }
        // ⭐ X360 UpdateParams @0x826FE5C8, case 1/14 (pseudocode lines 340-344):
        //     v48 = *(a1 + 136);                      // mSecondaryStream.meState
        //     v49 = v48 == 1 || v48 == 4 || *(a1 + 166);  // Secondary.IsPlaying()
        //     if ( !v49 ) *(a1 + 260) = 0;            // mEATraxStream.mbInternalPause = false
        // +260 is the EA TRAX stream's mbInternalPause (its base +88); +261 is
        // mbStreamPaused, which the prologue above already writes for all three streams
        // every frame. This arm used to call SetStreamPaused(false) -- the WRONG BYTE, and
        // the only writer of mbInternalPause anywhere is MusicStream::Update's
        // "new song from E_STOPPED" arm. So once any sting ducked EA Trax with
        // PauseWithFade(0.1f) (event start/end, car unlocked, picture paradise, showtime)
        // the EA Trax voice's PauseControl stayed at 1 FOR THE REST OF THE SESSION: the
        // stream still streamed and still had send gain, and was simply never unpaused
        // again. Measured: run 2 t=18..160 s sat at RMS ~300 with
        // `[sndstream] gain slot=1 ... state=1 pause=1`, against RMS ~1800 in the
        // no-event run 1.
        if (!mSecondaryStream.IsPlaying())
            mEATraxStream.SetInternalPaused(false);
        // X360 line 348-353: the select-song gate is `!EATrax.IsPlaying() &&
        // !Secondary.IsPlaying() && !v22`, where v22 is the same "streams paused"
        // flag the prologue publishes -- a paused mix must not start a new song.
        if (!mEATraxStream.IsPlaying() && !mSecondaryStream.IsPlaying() &&
            !lbStreamsPaused)
        {
            Attrib::Gen::songlist lSongList(lpModule->GetGlobalData().SongList(), 0);
            const s32 liNumSongs = lSongList.NumSongs();
            s32 liTrack = mEaTraxData.SelectSong(liNumSongs, meMusicType);
            if (liTrack == -1)
            {
                // Playlist exhausted: refill mRemainingSongs and ask once more (the
                // X360 sets both 64-bit fields to all-ones inline here).
                mEaTraxData.mRemainingSongs.SetAll();
                liTrack = mEaTraxData.SelectSong(liNumSongs, meMusicType);
            }
            if (liTrack != -1)
            {
                mEaTraxData.SetCurrentSong(liTrack);
                Attrib::Gen::song lSong(lSongList.Songs(static_cast<u32>(liTrack)), 0);
                const char* lpcStream = lSong.Stream();
                const u32 luContentSpec = lpcStream
                    ? static_cast<u32>(CgsSound::Playback::Name::MakeHash(lpcStream)) : 0u;
                mEATraxStream.Queue(CgsSound::Playback::Name(static_cast<uintptr_t>(luContentSpec)), mpLogicModule, 1);

                // ⭐ THE IN-GAME "NOW PLAYING" POST (X360 @0x826FECCC..0x826FECF4). This is
                // the arm that actually puts the chyron on screen during play; the preview
                // post further down only fires while auditioning in the EA Trax menu, which
                // is why the overlay never appeared in game. Immediately after the Queue:
                //   826FECC4  addi r10, r18, 0x1EC  ; &mEaTraxData.mRemainingSongs
                //   826FECCC  li   r6, 0x18         ; 24-byte record
                //   826FECD0  li   r5, 0x1F6        ; GUI event 502
                //   826FECE4/E8  std/std            ; the 128-bit mask copied in two halves
                //   826FECEC  stw  r31, 0xE0(r1)    ; +0x10 miSongIndex == liTrack
                //   826FECF0  stb  r16, 0xE4(r1)    ; +0x14 mbPreview == 0 (li r16,0 @0x826FE6D4)
                // mbPreview is ZERO here -- that is what lets the consumer's tail persist the
                // track to the profile, which an audition must not do.
                {
                    BrnGui::GuiEATraxNewTrackEvent lNewTrack;
                    lNewTrack.mRemainingSongs = mEaTraxData.mRemainingSongs;
                    lNewTrack.miSongIndex     = liTrack;
                    lNewTrack.mbPreview       = 0;

                    CgsModule::VariableEventQueue<256, 16>* lpGuiOut =
                        (&lpModule->GetPreUpdateOutput().mGuiOutEventQueue);
                    lpGuiOut->AddEvent(
                        reinterpret_cast<const CgsModule::Event*>(&lNewTrack), 502, 24);
                }

            }
        }
        break;

    case E_MUSIC_TYPE_EVENT_START:
        if (mePrevMusicType != meMusicType)
        {
            mSecondaryStream.StopAndUnqueue(0.0f);
            mEATraxStream.PauseWithFade(0.1f);
            mSecondaryStream.Queue(GetEventStartContentSpec(lpGameModeInterface), mpLogicModule, 2);
        }
        break;

    case E_MUSIC_TYPE_EVENT_END:
        if (mFinishData.IsValid())
        {
            mSecondaryStream.StopAndUnqueue(0.0f);
            mEATraxStream.PauseWithFade(0.1f);
            if (mFinishData.GetRank() > 0 && mFinishData.GetRank() <= 4)
                mSecondaryStream.Queue(CgsSound::Playback::Name(KA_EVENT_END_RANK_NAMES[mFinishData.GetRank()]),
                                        mpLogicModule, 3);
            else
                mSecondaryStream.Queue(GetEventEndContentSpec(lpGameModeInterface, mFinishData), mpLogicModule, 3);
            mFinishData.Invalidate();
        }
        break;

    case E_MUSIC_TYPE_JUNKYARD:
        break;

    case E_MUSIC_TYPE_CAR_UNLOCKED:
        if (mePrevMusicType != meMusicType)
        {
            mSecondaryStream.StopAndUnqueue(0.1f);
            mEATraxStream.PauseWithFade(0.1f);
            CGS_ASSERT_AT(mCarUnlockName.GetValue() != KU_NULL_NAME,
                       "mCarUnlockName != CgsSound::Playback::K_NULL_NAME", CGS_ARTIST_CGSSTRINGUTILS_H_FILE, 838);
            mSecondaryStream.Queue(mCarUnlockName, mpLogicModule, 5);
            mCarUnlockName = CgsSound::Playback::Name(static_cast<uintptr_t>(KU_NULL_NAME));
        }
        mePendingMusicType = E_MUSIC_TYPE_NONE;
        break;

    case E_MUSIC_TYPE_PICTURE_PARADISE:
        if (lbCustomSoundtrack)
        {
            if (mSecondaryStream.IsPlaying())
                mSecondaryStream.StopAndUnqueue(0.0f);
            break;
        }
        if (mePrevMusicType != meMusicType)
        {
            mSecondaryStream.StopAndUnqueue(0.0f);
            mEATraxStream.PauseWithFade(0.1f);
        }
        if (!mSecondaryStream.IsPlaying())
        {
            CGS_ASSERT(miPicParadiseMusic < KI_NUM_PICTURE_PARADISE_NAMES,
                       "miPicParadiseMusic < KI_NUM_PICTURE_PARADISE_NAMES");
            const ClassicalMusicData& lrTrack =
                KA_CLASSICAL_MUSIC_DATA[miPicParadiseMusic % KI_NUM_PICTURE_PARADISE_NAMES];
            CGS_ASSERT(lrTrack.mpcStream != 0,
                       "KA_CLASSICAL_MUSIC_DATA[ miPicParadiseMusic ].mpcStream");
            mSecondaryStream.Queue(CgsSound::Playback::Name(static_cast<uintptr_t>(
                static_cast<u32>(CgsSound::Playback::Name::MakeHash(lrTrack.mpcStream)))), mpLogicModule, 6);
            BrnGui::GuiClassicalChyronEvent lEvent = {};
            lEvent.miPieceIndex = miPicParadiseMusic;
            CGS_ASSERT(lrTrack.mpcComposerTextId != 0,
                       "KA_CLASSICAL_MUSIC_DATA[ miPicParadiseMusic ].mpcComposerTextId");
            CGS_ASSERT(lrTrack.mpcWorkTextId != 0,
                       "KA_CLASSICAL_MUSIC_DATA[ miPicParadiseMusic ].mpcWorkTextId");
            CGS_ASSERT(std::strlen(lrTrack.mpcComposerTextId) < sizeof(lEvent.macComposerTextId),
                       "String too long");
            CGS_ASSERT(std::strlen(lrTrack.mpcWorkTextId) < sizeof(lEvent.macWorkTextId),
                       "String too long");
            std::strcpy(lEvent.macComposerTextId, lrTrack.mpcComposerTextId);
            std::strcpy(lEvent.macWorkTextId, lrTrack.mpcWorkTextId);
            CgsModule::VariableEventQueue<256, 16>* lpGuiOut =
                (&lpModule->GetPreUpdateOutput().mGuiOutEventQueue);
            lpGuiOut->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lEvent),
                               503, sizeof(lEvent));
            miPicParadiseMusic = (miPicParadiseMusic + 1) % KI_NUM_PICTURE_PARADISE_NAMES;
        }
        break;

    case E_MUSIC_TYPE_SHOWTIME:
        if (mePrevMusicType != meMusicType)
        {
            mSecondaryStream.StopAndUnqueue(0.0f);
            mEATraxStream.PauseWithFade(0.1f);
            mSecondaryStream.Queue(CgsSound::Playback::Name(static_cast<uintptr_t>(
                static_cast<u32>(CgsSound::Playback::Name::MakeHash("ShowtimeStart")))), mpLogicModule, 11);
        }
        mePendingMusicType = E_MUSIC_TYPE_NONE;
        break;

    case E_MUSIC_TYPE_MENU:
        if (!mMusicStreamMenu.IsPlaying() &&
            (!lbCustomSoundtrack || mbMenuStreamOverCustom))
        {
            mMusicStreamMenu.StopAndUnqueue(0.1f);
            CGS_ASSERT_AT(mMenuStreamName.GetValue() != KU_NULL_NAME,
                       "mMenuStreamName != CgsSound::Playback::K_NULL_NAME", CGS_ARTIST_CGSSTRINGUTILS_H_FILE, 855);
            mMusicStreamMenu.Queue(mMenuStreamName, mpLogicModule, 12);
            // X360 @0x826FF68C..690: `stw r16(=0), 0x1FC(r18); stw r16, 0x200(r18)` -- the two
            // preview cursors are ZEROED here (Notify's clear arm is the one that writes -1).
            mEaTraxData.miPreviewSong = 0;
            mEaTraxData.miPreviousPreviewSong = 0;
        }
        // X360 @0x826FF694..6D0:
        //     if (menu.prevVoiceStage != menu.voiceStage && menu.voiceStage == 6)
        //         AddEvent(module + 0x4EB0 /*PreUpdateOutput GuiOut*/, &byte, 504, 1);
        // GuiOut 504 is the MovieManager's "audio ready" (RecvEvent @0x824F9688: 6 -> 7);
        // the GuiModule feeds it from the sound module's GuiOut queue every frame.
        if (mMusicStreamMenu.HasVoiceStartedPlaying())
        {
            u8 lu8AudioReady = 0;
            CgsModule::VariableEventQueue<256, 16>* lpGuiOut =
                (&lpModule->GetPreUpdateOutput().mGuiOutEventQueue);
            lpGuiOut->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lu8AudioReady),
                               504, 1);
        }
        break;

    default:
        CGS_FAIL("UpdateParams : Unexpected type");
        break;
    }

    mEATraxStream.Update(mpStreamingStateManager, afDeltaTime);
    mSecondaryStream.Update(mpStreamingStateManager, afDeltaTime);
    mMusicStreamMenu.Update(mpStreamingStateManager, afDeltaTime);
    mJunkyardStream.Update(mpStreamingStateManager, afDeltaTime);
}

void MusicEffect::ProcessUpdate()
{
    using Nicotine::DMixIO;

    // X360 0x826F6D70 opens with `if (mbHoldVolumes) return;` -- message 15 freezes the
    // mixer sends the effect publishes (used over transitions that must not re-duck).
    if (mbHoldVolumes)
        return;

    // The locals are DWARF's (BrnMusicEffect.cpp:921 lfVolume, :924 lfLowPassFreq, :940 lfSecondaryStreamVolume, :948
    // lfMenuMusicVolume, :956 lfJunkyardVolume, :964 lfVideoVolume, :967 lVideoVolumeEvent). The PS3 line table
    // (:921..:927) reads both mixer values before the three stream stores, which is why ARTIST holds the volume in f29
    // across the low-pass read (0x826F6DB0).
    f32 lfVolume = GetRWACMixerOutputValue(mEATraxStream.GetOutputSlot(), DMixIO::DMX_VOL);
    if (KB_MUSIC_MUTE)
        lfVolume = 0.0f;
    f32 lfLowPassFreq = GetRWACMixerOutputValue(8, DMixIO::DMX_FREQ);
    mEATraxStream.SetVolume(lfVolume);
    // X360 0x826F6E18: `lfs f13, 0x40(r31)` -- the EA Trax high-pass follows the JumpHpf sub-object's current frequency.
    mEATraxStream.SetHighPassFreq(mJumpHpf.GetFrequency());
    mEATraxStream.SetLowPassFreq(lfLowPassFreq);

    // This effect's own dynamic-mixer INPUT 0 -- "EA Trax is audible right now, at this music-volume setting"
    // (X360 0x826F6E2C..0x826F6EB0; the PS3 line table :932 / :936 is an if / else with the two calls, which ARTIST
    // merges into one). The condition is the stream's inline IsPlaying() (BrnMusicEffect.h:932) and !IsPaused()
    // (h:952); the controller is read without a null test.
    if (mEATraxStream.IsPlaying() && !mEATraxStream.IsPaused())
    {
        SetMixerInputValue(0, 0x7FFF * mpMixerControl->GetMusicVolumeForMixer() / 11);
    }
    else
    {
        SetMixerInputValue(0, 0);
    }

    f32 lfSecondaryStreamVolume = GetRWACMixerOutputValue(mSecondaryStream.GetOutputSlot(), DMixIO::DMX_VOL);
    if (KB_MUSIC_MUTE)
        lfSecondaryStreamVolume = 0.0f;
    mSecondaryStream.SetVolume(lfSecondaryStreamVolume);
    mSecondaryStream.SetHighPassFreq(0.0f);
    mSecondaryStream.SetLowPassFreq(96000.0f);

    f32 lfMenuMusicVolume = GetRWACMixerOutputValue(mMusicStreamMenu.GetOutputSlot(), DMixIO::DMX_VOL);
    if (KB_MUSIC_MUTE)
        lfMenuMusicVolume = 0.0f;
    mMusicStreamMenu.SetVolume(lfMenuMusicVolume);
    mMusicStreamMenu.SetHighPassFreq(0.0f);
    mMusicStreamMenu.SetLowPassFreq(96000.0f);

    f32 lfJunkyardVolume = GetRWACMixerOutputValue(mJunkyardStream.GetOutputSlot(), DMixIO::DMX_VOL);
    if (KB_MUSIC_MUTE)
        lfJunkyardVolume = 0.0f;
    mJunkyardStream.SetVolume(lfJunkyardVolume);
    mJunkyardStream.SetHighPassFreq(0.0f);
    mJunkyardStream.SetLowPassFreq(96000.0f);

    // X360 0x826F6F44..0x826F6F74: mixer output 9 is the music level the front end shows; it is republished as the GuiOut
    // event 513 (GuiVideoVolumeEvent, DWARF BrnGuiEventTypeDefs.h:12365) only when it changes. `*(this + 0x28) + 0x4EB0` is
    // the sound logic module's PreUpdateOutput, whose first member is the GuiOut queue.
    f32 lfVideoVolume = GetRWACMixerOutputValue(9, DMixIO::DMX_VOL);
    if (lfVideoVolume != mfLastVideoVolume)
    {
        BrnGui::GuiVideoVolumeEvent lVideoVolumeEvent;
        lVideoVolumeEvent.mfVideoVolume = lfVideoVolume;
        static_cast<Module::SoundLogicModule*>(mpLogicModule)->GetPreUpdateOutput().mGuiOutEventQueue.AddGuiEvent(lVideoVolumeEvent);
        mfLastVideoVolume = lfVideoVolume;
    }
}

// X360 0x826BBAF8. Thirteen message ids (jump table 0x826BBB64, cases 0..33 == ids
// 7..40); every other id asserts "Notify : Unexpected event".
void MusicEffect::Notify(const CgsSound::Io::MessageHeader* apMessage)
{
    CGS_ASSERT_AT(apMessage != 0, "lpMessageHeader", BRN_MUSICEFFECT_CPP_FILE, 1052);   // falls through (no early return)

    const s16 li16Event = apMessage->GetEventId();
    const u8* lpuPayload =
        reinterpret_cast<const u8*>(apMessage) + sizeof(CgsSound::Io::MessageHeader);

    switch (li16Event)
    {
    case 7:   // E_SOUNDMESSAGE_EATRAX -- the playlist masks (GUI 458).
    {
        // X360 0x826BBBEC: payload[0x10..0x1F] -> mAvailableInEventSongs (+0x00),
        // payload[0x00..0x0F] -> mAvailableInFreeBurnSongs (+0x10), mRemainingSongs = -1.
        std::memcpy(&mEaTraxData.mAvailableInEventSongs, lpuPayload + 16,
                    sizeof(mEaTraxData.mAvailableInEventSongs));
        std::memcpy(&mEaTraxData.mAvailableInFreeBurnSongs, lpuPayload,
                    sizeof(mEaTraxData.mAvailableInFreeBurnSongs));
        mEaTraxData.mRemainingSongs.SetAll();
        mEaTraxData.mbPendingChange = true;
        break;
    }
    case 8:   // E_SOUNDMESSAGE_EATRAX_LAST_PLAYED_INDEXES (GUI 459) -- restore state.
        // X360 0x826BBCD4: payload[0x00..0x0F] -> mRemainingSongs, payload+0x14 ->
        // miPicParadiseMusic (the saved classical-track cursor).
        std::memcpy(&mEaTraxData.mRemainingSongs, lpuPayload,
                    sizeof(mEaTraxData.mRemainingSongs));
        std::memcpy(&miPicParadiseMusic, lpuPayload + 20, sizeof(miPicParadiseMusic));
        break;

    case 9:   // E_SOUNDMESSAGE_EATRAX_PREVIEW (GUI 460).
        // X360 0x826BBCFC.
        mEaTraxData.miPreviousPreviewSong = mEaTraxData.miPreviewSong;
        std::memcpy(&mEaTraxData.miPreviewSong, lpuPayload,
                    sizeof(mEaTraxData.miPreviewSong));
        mEaTraxData.mbPlayFromEATraxSlider = (lpuPayload[4] != 0);
        break;

    case 10:  // E_SOUNDMESSAGE_EATRAX_ADVANCE_TRACK (GUI 461) -- "skip".
        if (mEATraxStream.IsPlaying())
            mEATraxStream.StopAndUnqueue(1.0f);
        break;

    case 11:  // E_SOUNDMESSAGE_EATRAX_PLAY_ORDER (GUI 462).
        // X360 0x826BBD1C.
        std::memcpy(&mEaTraxData.mePlayOrder, lpuPayload,
                    sizeof(mEaTraxData.mePlayOrder));
        break;

    case 13:  // E_SOUNDMESSAGE_PLAY_MUSIC_ON_MENU_STREAM (GUI 23 / 469).
    {
        // X360 0x826BBEF4 reads the message at +0x10 (u32 name), +0x14 and +0x15.
        const BrnSound::MusicOnMenuStreamData& lrData =
            *reinterpret_cast<const BrnSound::MusicOnMenuStreamData*>(lpuPayload);
        const u32 luName = lrData.muStreamNameHash;
        const bool lbIsVideo = (lrData.mbFromVideo != 0);
        const bool lbOverCustom = (lrData.mbPlayOverCustomSoundtrack != 0);
        if (!mbMenuStreamIsVideo || lbIsVideo)
        {
            if (luName == KU_NULL_NAME)
            {
                mMenuStreamName = CgsSound::Playback::Name(static_cast<uintptr_t>(KU_NULL_NAME));
                mMusicStreamMenu.StopAndUnqueue(0.1f);
                mEaTraxData.miPreviewSong = -1;
                mEaTraxData.miPreviousPreviewSong = -1;
                mePendingMusicType = E_MUSIC_TYPE_NONE;
                mbMenuStreamIsVideo = false;
            }
            else
            {
                mePendingMusicType = E_MUSIC_TYPE_MENU;
                // X360: `mMenuStreamName = GetStreamFromVideoName(name)` @0x826BB9B0 -- a
                // pass-through unless the name is the "intro" video sentinel, which resolves
                // the localised INTRO stream through the stream mappings +
                // languagestreamconfiguration[meLanguage].
                mMenuStreamName = GetStreamFromVideoName(CgsSound::Playback::Name(static_cast<uintptr_t>(luName)));
                mbMenuStreamIsVideo = lbIsVideo;
                mbMenuStreamOverCustom = lbOverCustom;
                if (lbIsVideo && mEATraxStream.IsPlaying())
                    mEATraxStream.StopAndUnqueue(1.0f);
            }
        }
        break;
    }

    case 14:  // E_SOUNDMESSAGE_MUSIC_JUMP_FILTER.
    {
        // X360 0x826BBDC8..0x826BBEC8: payload byte 0 (`lbz 0x10(msg)`) is "open".
        //   open : if the player car is neither fatally crashing (car+0x77B) nor
        //          crashing (car+0x77A) -> assert(mJumpHpf.Prepare(OPEN_FREQUENCY, OPEN_TIME))
        //   close: assert(mJumpHpf.Release(CLOSE_TIME))
        if (lpuPayload[0] != 0)
        {
            Module::SoundLogicModule* lpModule =
                static_cast<Module::SoundLogicModule*>(mpLogicModule);
            const BrnSound::Module::Io::RootInputBuffer::VehicleInterface& lrIface =
                lpModule->GetBrnInputStructure()->GetVehicleInterface();
            const bool lbPlayerCrashing =
                lrIface.IsPlayerCarFatalyCrashing() || lrIface.IsPlayerCarCrashing();
            if (!lbPlayerCrashing)
            {
                const bool lbPrepared =
                    mJumpHpf.Prepare(KF_JUMP_HPF_OPEN_FREQUENCY, KF_JUMP_HPF_OPEN_TIME);
                CGS_ASSERT_AT(lbPrepared, "mJumpHpf.Prepare(KF_JUMP_HPF_OPEN_FREQUENCY, KF_JUMP_HPF_OPEN_TIME)", BRN_MUSICEFFECT_CPP_FILE, 1154);
                (void)lbPrepared;
            }
        }
        else
        {
            const bool lbReleased = mJumpHpf.Release(KF_JUMP_HPF_CLOSE_TIME);
            CGS_ASSERT_AT(lbReleased, "mJumpHpf.Release(KF_JUMP_HPF_CLOSE_TIME)", BRN_MUSICEFFECT_CPP_FILE, 1160);
            (void)lbReleased;
        }
        break;
    }

    case 15:  // E_SOUNDMESSAGE_HOLD_VOLUMES.
        mbHoldVolumes = (lpuPayload[0] != 0);
        break;

    case 23:  // E_SOUND_MESSAGE_EVENT_RESULTS (game action 37's ShowModeResultsAction).
    {
        using namespace BrnGameState::GameStateModuleIO;
        const CgsSound::Io::Message<ShowModeResultsAction>* lpMessage =
            static_cast<const CgsSound::Io::Message<ShowModeResultsAction>*>(apMessage);
        const bool lbWonEvent = lpMessage->mData.mu8FieldE0 &&
            (!lpMessage->mData.mu8FieldE1 ||
             lpMessage->mData.meGameModeType == E_MODE_ROAD_RAGE ||
             lpMessage->mData.meGameModeType == E_MODE_STUNT_ATTACK);
        // ARTIST 0x826BBD74 reads message +0x5C, or payload +0x4C after
        // the 16-byte MessageHeader. The result gate is at message +0xEC.
        mFinishData.Update(lpMessage->mData.mu8FieldDC ? lpMessage->mData.miField4C : 0,
                           lbWonEvent);
        break;
    }

    case 24:  // E_SOUND_MESSAGE_SHOWTIME_INTRO.
        mePendingMusicType = E_MUSIC_TYPE_SHOWTIME;
        break;

    case 28:  // E_SOUND_MESSAGE_PLAY_SEQUENCE (the car-unlock sting).
    {
        const CgsSound::Io::Message<CgsSound::Playback::Name>* lpMessage =
            static_cast<const CgsSound::Io::Message<CgsSound::Playback::Name>*>(apMessage);
        mCarUnlockName = lpMessage->mData;
        mePendingMusicType = E_MUSIC_TYPE_CAR_UNLOCKED;
        break;
    }

    case 33:  // E_SOUNDMESSAGE_SPEECH_SET_LANGUAGE.
    {
        // X360 @0x826BBAF8 case 0x21: `meLanguage = SpeechEffect::GetLanguage(*(msg + 16))`
        // -- the CgsLanguage payload word mapped onto AttribSys eLanguage, read back by
        // GetStreamFromVideoName.
        s32 liCgsLanguage = 0;
        std::memcpy(&liCgsLanguage, lpuPayload, sizeof(liCgsLanguage));
        meLanguage = SpeechEffect::GetLanguage(liCgsLanguage);
        break;
    }

    case 40:  // E_SOUNDMESSAGE_IN_JUNKYARD.
    {
        s32 leAmbience = E_JUNKYARD_AMBIENCE_NONE;
        std::memcpy(&leAmbience, lpuPayload, sizeof(leAmbience));
        meJunkyardAmbience = leAmbience;
        if (leAmbience == E_JUNKYARD_AMBIENCE_NONE)
        {
            if (mJunkyardStream.IsPlaying())
                mJunkyardStream.StopAndUnqueue(0.5f);
        }
        else if (leAmbience == E_JUNKYARD_AMBIENCE_NEW_PROFILE)
        {
            if (IsCustomSoundtrackActive())
            {
                meJunkyardAmbience = E_JUNKYARD_AMBIENCE_NONE;
            }
            else
            {
                mJunkyardStream.StopAndUnqueue(0.1f);
                mJunkyardStream.Queue(CgsSound::Playback::Name(static_cast<uintptr_t>(static_cast<u32>(
                    CgsSound::Playback::Name::MakeHash("JunkyardWithMusic")))), mpLogicModule, 13);
            }
        }
        else if (leAmbience < E_JUNKYARD_AMBIENCE_COUNT)
        {
            mJunkyardStream.StopAndUnqueue(0.1f);
            mJunkyardStream.Queue(CgsSound::Playback::Name(static_cast<uintptr_t>(static_cast<u32>(
                CgsSound::Playback::Name::MakeHash("Junkyard")))), mpLogicModule, 13);
        }
        else
        {
            CGS_FAIL_AT("Unhandled junkyard ambience type", BRN_MUSICEFFECT_CPP_FILE, 1281);
        }
        break;
    }

    default:
        CGS_FAIL_STREAM_AT("Notify : Unexpected event " << apMessage->GetEventId() << "\n", BRN_MUSICEFFECT_CPP_FILE, 1289);
        break;
    }
}

} // namespace Logic
} // namespace BrnSound

#undef CGS_ARTIST_FILE
