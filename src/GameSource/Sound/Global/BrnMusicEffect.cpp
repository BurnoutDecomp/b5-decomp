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
#include "GameShared/GameClasses/Language/CgsSku.h"       // CgsLanguage::ELanguage (message 33)
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"     // BrnGui::GuiEventAudioTraxLastPlayedIndexes (GUI event 459)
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
// DWARF BrnMusicEffect.cpp:46 / :48 (0x820AA548 / 0x820AA550); :47 KF_MUSIC_PREVIEW_FADE_TIME (1.0, 0x820AA54C) has no reader, and an
// unread word stays in the block only when the constant is external.
const f32 KF_MUSIC_FADE_TIME = 2.0f;
extern const f32 KF_MUSIC_PREVIEW_FADE_TIME = 1.0f;
const f32 KF_JUNKYARD_AMBIENCE_FADE_TIME = 0.5f;
const char* KPC_START_SCREEN_MUSIC = "Guns_And_Roses";   // DWARF :37 (external), 0x82F2CE5C; no ARTIST reader
bool KB_MUSIC_MUTE = false;
static f32 KF_MUSIC_HIGH_PASS_ORDER = 4.0f;
static f32 KF_MUSIC_LOW_PASS_ORDER = 4.0f;
static f32 KF_MUSIC_HIGH_PASS_Q = 0.95f;
static f32 KF_MUSIC_LOW_PASS_Q = 0.99f;
static f32 KF_JUMP_HPF_OPEN_FREQUENCY = 2000.0f;
static f32 KF_JUMP_HPF_OPEN_TIME = 3.0f;
static f32 KF_JUMP_HPF_CLOSE_TIME = 1.0f;

// DWARF `const char *[6] KAPC_RACE_END_NAMES`; ARTIST 0x82F2CE7C (writable, right after the jump filter's close time). UpdateParams
// takes entries 1..4, by finishing position.
const s32 KI_NUM_RACE_END_NAMES = 6;
static const char* KAPC_RACE_END_NAMES[KI_NUM_RACE_END_NAMES] =
{
    "INVALID_ASSET",
    "00Race_End_RANK_01", "00Race_End_RANK_02",
    "00Race_End_RANK_03", "00Race_End_RANK_04", "00Race_End_RANK_05"
};

// DWARF BrnMusicEffect.cpp:60 `const Name K_INTRO_MOVIE_NAME` (internal linkage, no extern): ARTIST's startup initialiser 0x82C62E50
// stores MakeHash("intro") (string 0x8205C444) in dword_830080AC.
const CgsSound::Playback::Name K_INTRO_MOVIE_NAME("intro");

// DWARF BrnMusicEffect.cpp:62; ARTIST 0x820AA554, read by MusicStream::UpdateVoiceParams (0x826BB80C).
const f32 KF_MIN_LPF_FREQ = 300.0f;

// DWARF BrnMusicEffect.cpp:65 `const float32_t KF_JUMPHPF_OPENING_FREQ` (value not in the PS3 dump). ARTIST's
// .rdata holds 230.0 at 0x820AA558, in declaration order after the 300.0 of KF_MIN_LPF_FREQ (:62) and before
// KAPC_RACE_END_NAMES (:79, 0x820AA560); JumpHpf::Construct / Prepare / Release read it as the rest frequency.
// Notify(14) opens towards KF_JUMP_HPF_OPEN_FREQUENCY (2 kHz) over 3 s; Notify(14, closed) / a crash closes
// back to it over 1 s.
const f32 KF_JUMPHPF_OPENING_FREQ = 230.0f;

namespace
{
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
}

// ---------------------------------------------------------------------------------
// EaTraxData
// ---------------------------------------------------------------------------------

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
    mPreviewTrack.Flush(-1);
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
s32 MusicEffect::EaTraxData::SelectSong(s32 liTotalSongs, EMusicType leCurrentMusicType) const
{
    const CgsContainers::FastBitArray<128>* lpAvailableSongs =
        (leCurrentMusicType == E_MUSIC_TYPE_EA_TRAX_FREEBURN) ? &mAvailableInFreeBurnSongs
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

// @ 0x826C8D50 (DWARF BrnMusicEffect.h:666). ARTIST does not construct the junkyard stream here.
MusicEffect::MusicEffect()
{
    mEaTraxData.Construct();
    mEATraxStream.Construct();
    mSecondaryStream.Construct();
    mMusicStreamMenu.Construct();
    mFinishData.Construct();
    mpStreamingStateManager = 0;
    mpMixerControl          = 0;
    meSpecialCaseMusic      = E_MUSIC_TYPE_NONE;
    mfLastVideoVolume       = 1.1754944e-38f;   /* 0x820B3750 */
    miPicParadiseMusic      = 0;
}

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
    meSpecialCaseMusic = E_MUSIC_TYPE_NONE;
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
    mMusicType.Flush(E_MUSIC_TYPE_NONE);
    miPicParadiseMusic = 0;
    mbHoldVolumes = false;
    // X360 0x8269CE48..0x8269CE50 (inlined JumpHpf::Construct): state CONSTRUCTED,
    // start frequency flt_820AA558 = 230 Hz, current frequency flt_82001CC0 = 0.
    mJumpHpf.Construct();
    meLanguage = AttribSys::Enums::eLanguage::English;
    mbRewardCreditsMusic = false;
    mbOverrideCustomSoundtracks = false;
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

// @ 0x8269CE70 (DWARF BrnMusicEffect.cpp:1309).
EMusicType MusicEffect::GetMusicType(const Module::Io::RootInputBuffer::GameModeOutputInterface* lpGameModeInterface) const
{
    using namespace BrnGameState::GameStateModuleIO;

    const EGameModeState leState = lpGameModeInterface->GetCurrentState()->GetGameModeState();   // :1311
    EMusicType leResult = E_MUSIC_TYPE_NONE;                                                     // :1313

    if (CameraControl::GetCameraModeFromLogicModule(GetBrnLogicModule()) == E_CAMERA_MODE_PICTURE_PARADISE)
    {
        leResult = E_MUSIC_TYPE_PICTURE_PARADISE;
    }
    else if (meSpecialCaseMusic != E_MUSIC_TYPE_NONE)
    {
        leResult = meSpecialCaseMusic;
    }
    else if (meJunkyardAmbience != E_JUNKYARD_AMBIENCE_NONE)
    {
        leResult = E_MUSIC_TYPE_NONE;
    }
    else
    {
        switch (lpGameModeInterface->GetCurrentState()->GetGameModeType())
        {
        case E_MODE_NONE:
        case E_MODE_ONLINE_FREE_BURN_LOBBY:
            leResult = E_MUSIC_TYPE_EA_TRAX_FREEBURN;
            break;

        case E_MODE_OFFLINE_RACE:
        case E_MODE_PURSUIT:
        case E_MODE_TRAFFIC_ATTACK:
            if (leState == E_GMS_COUNTDOWN)
            {
                leResult = E_MUSIC_TYPE_RACE_INTRO;
            }
            else if (leState == E_GMS_IN_PROGRESS)
            {
                leResult = E_MUSIC_TYPE_EA_TRAX;
            }
            else if (leState == E_GMS_OUTRO || leState == E_GMS_RESULTS)
            {
                leResult = E_MUSIC_TYPE_RACE_FINISH;
            }
            break;

        case E_MODE_ROAD_RAGE:
        case E_MODE_BURNING_ROUTE:
        case E_MODE_STUNT_ATTACK:
        case E_MODE_MARKED_MAN:
            if (leState == E_GMS_COUNTDOWN || leState == E_GMS_INTRO)
            {
                leResult = E_MUSIC_TYPE_RACE_INTRO;
            }
            else if (leState == E_GMS_IN_PROGRESS)
            {
                leResult = E_MUSIC_TYPE_EA_TRAX;
            }
            else if (leState == E_GMS_OUTRO || leState == E_GMS_RESULTS)
            {
                leResult = E_MUSIC_TYPE_RACE_FINISH;
            }
            break;

        case E_MODE_ONLINE_RACE:
            if (leState == E_GMS_IN_PROGRESS)
            {
                leResult = E_MUSIC_TYPE_EA_TRAX;
            }
            else if (leState == E_GMS_OUTRO || leState == E_GMS_RESULTS)
            {
                leResult = E_MUSIC_TYPE_RACE_FINISH;
            }
            break;

        case E_MODE_OFFLINE_SHOWTIME:
            if (leState == E_GMS_OUTRO || leState == E_GMS_RESULTS)
            {
                leResult = E_MUSIC_TYPE_RACE_FINISH;
            }
            break;
        }
    }
    return leResult;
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
    if (mMusicType.GetCurrent() == E_MUSIC_TYPE_EA_TRAX ||
        mMusicType.GetCurrent() == E_MUSIC_TYPE_EA_TRAX_FREEBURN)
    {
        const EaTraxData::EATraxArrayType* lpAvailableSongs =
            (mMusicType.GetCurrent() == E_MUSIC_TYPE_EA_TRAX_FREEBURN)
                ? &mEaTraxData.mAvailableInFreeBurnSongs : &mEaTraxData.mAvailableInEventSongs;
        if (!mEaTraxData.mRemainingSongs.IsBitSet(mEaTraxData.miSongIndex) ||
            !lpAvailableSongs->IsBitSet(mEaTraxData.miSongIndex))
        {
            mEATraxStream.FadeOut(KF_MUSIC_FADE_TIME);
        }
    }
    mEaTraxData.mRemainingSongs.UnSetBit(mEaTraxData.miSongIndex);
    mEaTraxData.mbPendingChange = false;
}

// ARTIST 0x826F6FD0 handles a changed preview index on the menu stream. The
// preview slider selects output 1, while the other menu path selects output 10.
void MusicEffect::UpdatePreviewTrack(bool lbCustomSoundtrackActive)
{
    if (lbCustomSoundtrackActive && !mbOverrideCustomSoundtracks && mMusicStreamMenu.IsPlaying())
    {
        mMusicStreamMenu.FadeOut(0.0f);
        return;
    }

    if (!mEaTraxData.GetPreviewTrack().HasChanged())
        return;

    mMusicStreamMenu.FadeOut(1.0f);
    const s32 liPreviewTrack = mEaTraxData.GetPreviewTrack().GetCurrent();
    if (liPreviewTrack != -1 && !lbCustomSoundtrackActive)
    {
        Module::SoundLogicModule* lpLogicModule = GetBrnLogicModule();
        CGS_ASSERT_AT(lpLogicModule, "lpLogicModule", BRN_MUSICEFFECT_CPP_FILE, 1755);
        const Attrib::RefSpec& lEaTraxRefSpec = lpLogicModule->GetGlobalData().SongList();
        Attrib::Gen::songlist lSongListAttribs(lEaTraxRefSpec, 0);
        Attrib::Gen::song lSongAttribs(lSongListAttribs.Songs(static_cast<u32>(liPreviewTrack)), 0);

        mMusicStreamMenu.Queue(CgsSound::Playback::Name(lSongAttribs.StreamName()), GetLogicModule(),
                              mEaTraxData.mbPlayFromEATraxSlider ? 1 : 10);

        BrnGui::GuiEATraxNewTrackEvent lNewTrackEvent;
        lNewTrackEvent.mRemainingSongs = mEaTraxData.mRemainingSongs;
        lNewTrackEvent.miSongIndex = liPreviewTrack;
        lNewTrackEvent.mbPreview = 1;
        lpLogicModule->GetPreUpdateOutput().mGuiOutEventQueue.AddGuiEvent(lNewTrackEvent);
    }
    mEaTraxData.mPreviewTrack.Update(liPreviewTrack);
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

// DWARF BrnMusicEffect.cpp:1669, inlined in UpdateParams (ARTIST 0x826FE7D4..0x826FE7DC).
void MusicEffect::UpdatePause(bool lbPaused)
{
    mEATraxStream.SetPaused(lbPaused);
    mSecondaryStream.SetPaused(lbPaused);
    mJunkyardStream.SetPaused(lbPaused);
}

// @ 0x826FE5C8 (DWARF BrnMusicEffect.cpp:591).
void MusicEffect::UpdateParams(f32 lf32TimeStep)
{
    const bool lbCustomSoundtrackActive = IsCustomSoundtrackActive();   // :595

    Module::SoundLogicModule* lpLogicModule = GetBrnLogicModule();   // :599
    CGS_ASSERT_AT(lpLogicModule != 0, "lpLogicModule", BRN_MUSICEFFECT_CPP_FILE, 600);
    const Module::Io::RootInputBuffer::GameModeOutputInterface* lpGameModeInterface =   // :602
        lpLogicModule->GetBrnInputStructure()->GetGameModeInterface();
    CGS_ASSERT_AT(lpGameModeInterface != 0, "lpGameModeInterface", BRN_MUSICEFFECT_CPP_FILE, 603);

    mMusicType.Update(GetMusicType(lpGameModeInterface));

    if (GetBrnLogicModule()->GetBrnInputStructure()->GetVehicleInterface().IsPlayerCarFatalyCrashing() ||
        GetBrnLogicModule()->GetBrnInputStructure()->GetVehicleInterface().IsPlayerCarCrashing())
    {
        mJumpHpf.Release(KF_JUMP_HPF_CLOSE_TIME);
    }
    mJumpHpf.Update(lf32TimeStep);

    const bool lbGamePaused =   // :616
        (lpLogicModule->GetFrameInformation().IsPaused() && !lpLogicModule->GetFrameInformation().mbInReplay) ? 1 : 0;
    UpdatePause(lbGamePaused);
    UpdateSongs();
    UpdatePreviewTrack(lbCustomSoundtrackActive);

    switch (mMusicType.GetCurrent())
    {
    case E_MUSIC_TYPE_NONE:
        if (mMusicType.GetPrevious() == E_MUSIC_TYPE_EA_TRAX || mMusicType.GetPrevious() == E_MUSIC_TYPE_EA_TRAX_FREEBURN)
        {
            mEATraxStream.FadeToPause(KF_MUSIC_FADE_TIME);
        }
        break;

    case E_MUSIC_TYPE_EA_TRAX:
    case E_MUSIC_TYPE_EA_TRAX_FREEBURN:
        if (lbCustomSoundtrackActive)
        {
            if (mEATraxStream.IsPlaying())
            {
                mEATraxStream.FadeOut(0.0f);
            }
        }
        else
        {
            if (mMusicType.HasChanged())
            {
                const EaTraxData::EATraxArrayType* lpAvailableSongs =   // :655
                    (mMusicType.GetCurrent() == E_MUSIC_TYPE_EA_TRAX_FREEBURN) ? &mEaTraxData.mAvailableInFreeBurnSongs
                                                                               : &mEaTraxData.mAvailableInEventSongs;
                if (!lpAvailableSongs->IsBitSet(mEaTraxData.miSongIndex))
                {
                    mEATraxStream.FadeOut(KF_MUSIC_FADE_TIME);
                }
                if (mMusicType.GetPrevious() == E_MUSIC_TYPE_PICTURE_PARADISE)
                {
                    mSecondaryStream.FadeOut(0.1f /* 0x820ABB14 */);
                }
            }
            if (!mSecondaryStream.IsPlaying())
            {
                mEATraxStream.FadeFromPause(0.5f);
            }
            if (!mEATraxStream.IsPlaying() && !mSecondaryStream.IsPlaying() && !lbGamePaused)
            {
                const Attrib::RefSpec& lEaTraxRefSpec = lpLogicModule->GetGlobalData().SongList();   // :688
                Attrib::Gen::songlist lSongListAttribs(lEaTraxRefSpec, 0);                           // :689
                s32 liSong = mEaTraxData.SelectSong(lSongListAttribs.NumSongs(), mMusicType.GetCurrent());   // :691
                if (liSong == -1)
                {
                    mEaTraxData.mRemainingSongs.SetAll();
                    liSong = mEaTraxData.SelectSong(lSongListAttribs.NumSongs(), mMusicType.GetCurrent());
                }
                if (liSong != -1)
                {
                    mEaTraxData.SetCurrentSong(liSong);
                    Attrib::Gen::song lSongAttribs(lSongListAttribs.Songs(liSong), 0);   // :703
                    mEATraxStream.Queue(CgsSound::Playback::Name(lSongAttribs.StreamName()), GetLogicModule(), 1);

                    BrnGui::GuiEATraxNewTrackEvent lNewTrackEvent;   // :708
                    lNewTrackEvent.mRemainingSongs = mEaTraxData.mRemainingSongs;
                    lNewTrackEvent.miSongIndex     = liSong;
                    lNewTrackEvent.mbPreview       = false;
                    lpLogicModule->GetPreUpdateOutput().mGuiOutEventQueue.AddGuiEvent(lNewTrackEvent);
                }
            }
        }
        break;

    case E_MUSIC_TYPE_RACE_INTRO:
        if (mMusicType.HasChanged())
        {
            mSecondaryStream.FadeOut(0.0f);
            mEATraxStream.FadeToPause(0.1f);
            const CgsSound::Playback::Name lContentSpec = GetEventStartContentSpec(lpGameModeInterface);   // :726
            mSecondaryStream.Queue(lContentSpec, GetLogicModule(), 2);
        }
        break;

    case E_MUSIC_TYPE_RACE_FINISH:
        if (mFinishData.IsValid())
        {
            mSecondaryStream.FadeOut(0.0f);
            mEATraxStream.FadeToPause(0.1f);
            if (mFinishData.GetRank() > 0 && mFinishData.GetRank() <= 4)
            {
                const s32 liStreamIndex = mFinishData.GetRank();   // :742
                CGS_ASSERT_AT(( liStreamIndex >= 0 ) && ( liStreamIndex < KI_NUM_RACE_END_NAMES ),
                              "( liStreamIndex >= 0 ) && ( liStreamIndex < KI_NUM_RACE_END_NAMES )", BRN_MUSICEFFECT_CPP_FILE, 743);
                mSecondaryStream.Queue(CgsSound::Playback::Name(KAPC_RACE_END_NAMES[liStreamIndex]), GetLogicModule(), 3);
            }
            else
            {
                const CgsSound::Playback::Name lContentSpec = GetEventEndContentSpec(lpGameModeInterface, mFinishData);   // :749
                mSecondaryStream.Queue(lContentSpec, GetLogicModule(), 3);
            }
            mFinishData.Invalidate();
        }
        break;

    case E_MUSIC_TYPE_MEDAL_AWARDED:
        break;

    case E_MUSIC_TYPE_PICTURE_PARADISE:
        if (lbCustomSoundtrackActive)
        {
            if (mSecondaryStream.IsPlaying())
            {
                mSecondaryStream.FadeOut(0.0f);
            }
        }
        else
        {
            if (mMusicType.HasChanged())
            {
                mSecondaryStream.FadeOut(0.0f);
                mEATraxStream.FadeToPause(0.1f);
            }
            if (!mSecondaryStream.IsPlaying())
            {
                CGS_ASSERT_AT(miPicParadiseMusic < KI_NUM_PICTURE_PARADISE_NAMES,
                              "miPicParadiseMusic < KI_NUM_PICTURE_PARADISE_NAMES", BRN_MUSICEFFECT_CPP_FILE, 783);
                CGS_ASSERT_AT(KA_CLASSICAL_MUSIC_DATA[miPicParadiseMusic].mpcStream,
                              "KA_CLASSICAL_MUSIC_DATA[ miPicParadiseMusic ].mpcStream", BRN_MUSICEFFECT_CPP_FILE, 784);
                mSecondaryStream.Queue(CgsSound::Playback::Name(KA_CLASSICAL_MUSIC_DATA[miPicParadiseMusic].mpcStream),
                                       GetLogicModule(), 6);
                CGS_ASSERT_AT(KA_CLASSICAL_MUSIC_DATA[miPicParadiseMusic].mpcComposerTextId,
                              "KA_CLASSICAL_MUSIC_DATA[ miPicParadiseMusic ].mpcComposerTextId", BRN_MUSICEFFECT_CPP_FILE, 792);
                CGS_ASSERT_AT(KA_CLASSICAL_MUSIC_DATA[miPicParadiseMusic].mpcWorkTextId,
                              "KA_CLASSICAL_MUSIC_DATA[ miPicParadiseMusic ].mpcWorkTextId", BRN_MUSICEFFECT_CPP_FILE, 793);

                BrnGui::GuiClassicalChyronEvent lClassicalChyronEvent;   // :795
                lClassicalChyronEvent.miPieceIndex = miPicParadiseMusic;
                CgsCore::StrCpy(lClassicalChyronEvent.macComposerTextId, sizeof(lClassicalChyronEvent.macComposerTextId),
                                KA_CLASSICAL_MUSIC_DATA[miPicParadiseMusic].mpcComposerTextId);
                CgsCore::StrCpy(lClassicalChyronEvent.macWorkTextId, sizeof(lClassicalChyronEvent.macWorkTextId),
                                KA_CLASSICAL_MUSIC_DATA[miPicParadiseMusic].mpcWorkTextId);
                lpLogicModule->GetPreUpdateOutput().mGuiOutEventQueue.AddGuiEvent(lClassicalChyronEvent);
                miPicParadiseMusic = (miPicParadiseMusic + 1) % KI_NUM_PICTURE_PARADISE_NAMES;
            }
        }
        break;

    case E_MUSIC_TYPE_SHOWTIME_INTRO:
        if (mMusicType.HasChanged())
        {
            mSecondaryStream.FadeOut(0.0f);
            mEATraxStream.FadeToPause(0.1f);
            mSecondaryStream.Queue(CgsSound::Playback::Name("ShowtimeStart"), GetLogicModule(), 11);
        }
        meSpecialCaseMusic = E_MUSIC_TYPE_NONE;
        break;

    case E_MUSIC_TYPE_CAR_UNLOCK:
        if (mMusicType.HasChanged())
        {
            mSecondaryStream.FadeOut(0.1f);
            mEATraxStream.FadeToPause(0.1f);
            CGS_ASSERT_AT(mCarUnlockName != CgsSound::Playback::K_NULL_NAME,
                          "mCarUnlockName != CgsSound::Playback::K_NULL_NAME", BRN_MUSICEFFECT_CPP_FILE, 838);
            mSecondaryStream.Queue(mCarUnlockName, GetLogicModule(), 5);
            mCarUnlockName = CgsSound::Playback::K_NULL_NAME;
        }
        meSpecialCaseMusic = E_MUSIC_TYPE_NONE;
        break;

    case E_MUSIC_TYPE_START_SCREEN:
        if (!mMusicStreamMenu.IsPlaying() && (!lbCustomSoundtrackActive || mbOverrideCustomSoundtracks))
        {
            mMusicStreamMenu.FadeOut(0.1f);
            CGS_ASSERT_AT(mMenuStreamName != CgsSound::Playback::K_NULL_NAME,
                          "mMenuStreamName != CgsSound::Playback::K_NULL_NAME", BRN_MUSICEFFECT_CPP_FILE, 855);
            mMusicStreamMenu.Queue(mMenuStreamName, GetLogicModule(), 12);
            mEaTraxData.mPreviewTrack.Flush(0);
        }
        if (mMusicStreamMenu.meVoiceWrapperUpdateStage.HasChangedTo(CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_PLAYING))
        {
            BrnGui::GuiStreamStartedEvent lStreamStartedEvent;   // :869
            lpLogicModule->GetPreUpdateOutput().mGuiOutEventQueue.AddGuiEvent(lStreamStartedEvent);
        }
        break;

    default:
        CGS_FAIL_STREAM_AT("UpdateParams : Unexpected type " << mMusicType.GetCurrent() << "\n", BRN_MUSICEFFECT_CPP_FILE, 878);
        break;
    }

    mEATraxStream.Update(mpStreamingStateManager, lf32TimeStep);
    mSecondaryStream.Update(mpStreamingStateManager, lf32TimeStep);
    mMusicStreamMenu.Update(mpStreamingStateManager, lf32TimeStep);
    mJunkyardStream.Update(mpStreamingStateManager, lf32TimeStep);

    if (lbCustomSoundtrackActive && meJunkyardAmbience == E_JUNKYARD_AMBIENCE_NEW_PROFILE)
    {
        if (mJunkyardStream.IsPlaying())
        {
            mJunkyardStream.FadeOut(0.0f);
            meJunkyardAmbience = E_JUNKYARD_AMBIENCE_NONE;
        }
    }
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

// @ 0x826BBAF8 (DWARF BrnMusicEffect.cpp:1050).
void MusicEffect::Notify(const CgsSound::Io::MessageHeader* lpMessageHeader)
{
    CGS_ASSERT_AT(lpMessageHeader != 0, "lpMessageHeader", BRN_MUSICEFFECT_CPP_FILE, 1052);

    switch (lpMessageHeader->GetEventId())
    {
    case 7:   // E_SOUNDMESSAGE_EATRAX
    {
        typedef CgsSound::Io::Message<BrnGui::GuiEventAudioTraxUpdate> EaTraxMessage;
        const EaTraxMessage* lpMessage = static_cast<const EaTraxMessage*>(lpMessageHeader);   // :1058
        mEaTraxData.mAvailableInEventSongs    = lpMessage->mData.mEATraxEnabledInEvents;
        mEaTraxData.mAvailableInFreeBurnSongs = lpMessage->mData.mEATraxEnabledInFreeBurn;
        mEaTraxData.mRemainingSongs.SetAll();
        mEaTraxData.mbPendingChange = true;
        break;
    }

    case 8:   // E_SOUNDMESSAGE_EATRAX_LAST_PLAYED_INDEXES
    {
        const CgsSound::Io::Message<BrnGui::GuiEventAudioTraxLastPlayedIndexes>* lpMessage =   // :1070
            static_cast<const CgsSound::Io::Message<BrnGui::GuiEventAudioTraxLastPlayedIndexes>*>(lpMessageHeader);
        mEaTraxData.mRemainingSongs = lpMessage->mData.mRemainingSongs;
        miPicParadiseMusic          = lpMessage->mData.miLastPictureParadiseIndex;
        break;
    }

    case 9:   // E_SOUNDMESSAGE_EATRAX_PREVIEW
    {
        typedef CgsSound::Io::Message<BrnGui::GuiEventAudioTraxPreview> EaTraxPreviewMessage;
        const EaTraxPreviewMessage* lpMessage = static_cast<const EaTraxPreviewMessage*>(lpMessageHeader);   // :1080
        mEaTraxData.mPreviewTrack.Update(lpMessage->mData.miPreviewTrackIndex);
        mEaTraxData.mbPlayFromEATraxSlider = lpMessage->mData.mbPlayOnEATraxSlider;
        break;
    }

    case 11:  // E_SOUNDMESSAGE_EATRAX_PLAY_ORDER
    {
        const CgsSound::Io::Message<BrnGui::GuiEventAudioTraxPlayOrder>* lpMessage =   // :1088
            static_cast<const CgsSound::Io::Message<BrnGui::GuiEventAudioTraxPlayOrder>*>(lpMessageHeader);
        mEaTraxData.mePlayOrder = lpMessage->mData.meMode;
        break;
    }

    case 23:  // E_SOUND_MESSAGE_EVENT_RESULTS
    {
        using namespace BrnGameState::GameStateModuleIO;
        const CgsSound::Io::Message<ShowModeResultsAction>* lpMessage =   // :1097
            static_cast<const CgsSound::Io::Message<ShowModeResultsAction>*>(lpMessageHeader);
        bool lbWonEvent = false;   // :1100
        if (lpMessage->mData.mu8FieldE0)
        {
            if (!lpMessage->mData.mu8FieldE1 || lpMessage->mData.meGameModeType == E_MODE_ROAD_RAGE ||
                lpMessage->mData.meGameModeType == E_MODE_STUNT_ATTACK)
            {
                lbWonEvent = true;
            }
        }
        if (lpMessage->mData.mu8FieldDC)
        {
            mFinishData.Update(lpMessage->mData.miField4C, lbWonEvent);
        }
        else
        {
            mFinishData.Update(0, lbWonEvent);
        }
        break;
    }

    case 24:  // E_SOUND_MESSAGE_SHOWTIME_INTRO
        meSpecialCaseMusic = E_MUSIC_TYPE_SHOWTIME_INTRO;
        break;

    case 28:  // E_SOUND_MESSAGE_PLAY_SEQUENCE
    {
        const CgsSound::Io::Message<CgsSound::Playback::Name>* lpMessage =   // :1135
            static_cast<const CgsSound::Io::Message<CgsSound::Playback::Name>*>(lpMessageHeader);
        mCarUnlockName     = lpMessage->mData;
        meSpecialCaseMusic = E_MUSIC_TYPE_CAR_UNLOCK;
        break;
    }

    case 14:  // E_SOUNDMESSAGE_MUSIC_JUMP_FILTER
    {
        const CgsSound::Io::Message<bool>* lpMessage = static_cast<const CgsSound::Io::Message<bool>*>(lpMessageHeader);   // :1146
        if (lpMessage->mData)
        {
            if (!GetBrnLogicModule()->GetBrnInputStructure()->GetVehicleInterface().IsPlayerCarFatalyCrashing() &&
                !GetBrnLogicModule()->GetBrnInputStructure()->GetVehicleInterface().IsPlayerCarCrashing())
            {
                CGS_ASSERT_AT(mJumpHpf.Prepare(KF_JUMP_HPF_OPEN_FREQUENCY, KF_JUMP_HPF_OPEN_TIME),
                              "mJumpHpf.Prepare(KF_JUMP_HPF_OPEN_FREQUENCY, KF_JUMP_HPF_OPEN_TIME)", BRN_MUSICEFFECT_CPP_FILE, 1154);
            }
        }
        else
        {
            CGS_ASSERT_AT(mJumpHpf.Release(KF_JUMP_HPF_CLOSE_TIME), "mJumpHpf.Release(KF_JUMP_HPF_CLOSE_TIME)",
                          BRN_MUSICEFFECT_CPP_FILE, 1160);
        }
        break;
    }

    case 15:  // E_SOUNDMESSAGE_HOLD_VOLUMES
    {
        const CgsSound::Io::Message<bool>* lpMessage = static_cast<const CgsSound::Io::Message<bool>*>(lpMessageHeader);   // :1167
        mbHoldVolumes = lpMessage->mData;
        break;
    }

    case 33:  // E_SOUNDMESSAGE_SPEECH_SET_LANGUAGE
    {
        const CgsSound::Io::Message<CgsLanguage::ELanguage>* lpMessage =   // :1175
            static_cast<const CgsSound::Io::Message<CgsLanguage::ELanguage>*>(lpMessageHeader);
        meLanguage = SpeechEffect::GetLanguage(lpMessage->mData);
        break;
    }

    case 13:  // E_SOUNDMESSAGE_PLAY_MUSIC_ON_MENU_STREAM
    {
        const CgsSound::Io::Message<CgsGui::GuiEventPlayMusicOnMenuStream>* lpMessage =   // :1184
            static_cast<const CgsSound::Io::Message<CgsGui::GuiEventPlayMusicOnMenuStream>*>(lpMessageHeader);
        if (!mbRewardCreditsMusic || lpMessage->mData.mbRewardsScreenCredits)
        {
            if (lpMessage->mData.mName == CgsSound::Playback::K_NULL_NAME)
            {
                mMenuStreamName = CgsSound::Playback::K_NULL_NAME;
                mMusicStreamMenu.FadeOut(0.1f);
                mEaTraxData.mPreviewTrack.Flush(-1);
                meSpecialCaseMusic   = E_MUSIC_TYPE_NONE;
                mbRewardCreditsMusic = false;
            }
            else
            {
                meSpecialCaseMusic          = E_MUSIC_TYPE_START_SCREEN;
                mMenuStreamName             = GetStreamFromVideoName(lpMessage->mData.mName);
                mbRewardCreditsMusic        = lpMessage->mData.mbRewardsScreenCredits;
                mbOverrideCustomSoundtracks = lpMessage->mData.mbOverrideCustomSoundtracks;
                if (mbRewardCreditsMusic)
                {
                    if (mEATraxStream.IsPlaying())
                    {
                        mEATraxStream.FadeOut(1.0f);
                    }
                }
            }
        }
        break;
    }

    case 10:  // E_SOUNDMESSAGE_EATRAX_ADVANCE_TRACK
        if (mEATraxStream.IsPlaying())
        {
            mEATraxStream.FadeOut(1.0f);
        }
        break;

    case 40:  // E_SOUNDMESSAGE_IN_JUNKYARD
    {
        const CgsSound::Io::Message<EJunkyardAmbience>* lpMessage =   // :1235
            static_cast<const CgsSound::Io::Message<EJunkyardAmbience>*>(lpMessageHeader);
        meJunkyardAmbience = lpMessage->mData;
        switch (meJunkyardAmbience)
        {
        case E_JUNKYARD_AMBIENCE_NONE:
            if (mJunkyardStream.IsPlaying())
            {
                mJunkyardStream.FadeOut(KF_JUNKYARD_AMBIENCE_FADE_TIME);
            }
            break;

        case E_JUNKYARD_AMBIENCE_NEW_PROFILE:
            if (IsCustomSoundtrackActive())
            {
                meJunkyardAmbience = E_JUNKYARD_AMBIENCE_NONE;
            }
            else
            {
                mJunkyardStream.FadeOut(0.1f);
                mJunkyardStream.Queue(CgsSound::Playback::Name("JunkyardWithMusic"), GetLogicModule(), 13);
            }
            break;

        case E_JUNKYARD_AMBIENCE_STANDARD:
            mJunkyardStream.FadeOut(0.1f);
            mJunkyardStream.Queue(CgsSound::Playback::Name("Junkyard"), GetLogicModule(), 13);
            break;

        default:
            CGS_FAIL_AT("Unhandled junkyard ambience type", BRN_MUSICEFFECT_CPP_FILE, 1281);
            break;
        }
        break;
    }

    default:
        CGS_FAIL_STREAM_AT("Notify : Unexpected event " << lpMessageHeader->GetEventId() << "\n", BRN_MUSICEFFECT_CPP_FILE, 1289);
        break;
    }
}

} // namespace Logic
} // namespace BrnSound

#undef CGS_ARTIST_FILE
