#include "GameSource/Sound/Global/BrnMusicEffect.h"
#include "GameSource/Sound/Streaming/BrnStreamingStateManager.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Sound/CgsSoundUtils.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h" // GenericRwacFactory::SK_NAME
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"                // PlayerVoice::SK_PLAYER_SLOT_NAME
#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"   // MusicFiltVoiceSpec parameter names
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"        // MusicFiltVoiceSpec send name
#include "rw/math/fpu/scalar_operation.h"                                // rw::math::fpu::IsZero / Clamp

namespace BrnSound
{
namespace Logic
{
// Defined in BrnMusicEffect.cpp (:21..:30), the source this file's functions come from.
extern f32 KF_MUSIC_HIGH_PASS_ORDER;
extern f32 KF_MUSIC_LOW_PASS_ORDER;
extern f32 KF_MUSIC_HIGH_PASS_Q;
extern f32 KF_MUSIC_LOW_PASS_Q;
extern const f32 KF_MIN_LPF_FREQ;   // :62

// ARTIST 0x8269CB88: create parameters are populated when a song is queued. The original lives in
// BrnMusicEffect.cpp (its assert names that unity path, string 0x820ACDA8, line 323) and reads the
// two interned names from their statics (GenericRwacFactory::SK_NAME 0x83008650,
// PlayerVoice::SK_PLAYER_SLOT_NAME 0x830080A8).
void MusicStream::Queue(CgsSound::Playback::Name aContentSpec,
                        CgsSound::Logic::Module* apModule, u8 auOutputSlot)
{
    CGS_ASSERT_AT(apModule != 0, "lpLogicModule",
                  "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Global/BrnMusicEffect.cpp", 323);
    mParams.mpLogicModule = apModule;
    mParams.mFactoryName = static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue());
    mParams.mVoiceSpecName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("MusicFiltVoiceSpec"));
    mParams.mSlotName = static_cast<u32>(CgsSound::Playback::PlayerVoice::SK_PLAYER_SLOT_NAME.GetValue());
    mParams.mContentSpecName = static_cast<u32>(aContentSpec.GetValue());
    mParams.mSendName = static_cast<u32>(CgsSound::Playback::Name::MakeHash("Send01"));
    mParams.miSendIndex = 0;
    mParams.mSubMixVoiceID = 1;
    SetSongQueued(true);
    mu8QueuedOutputSlot = auOutputSlot;
}

void MusicStream::Update(Streaming::StreamingStateManager* lpStreamingStateManager, f32 lf32TimeStep)
{
    switch (meMusicState)
    {
    case E_MUSIC_STATE_NOT_PLAYING:
        if (mbSongQueued)
        {
            // ARTIST 0x82687250..0x82687294 assembles both requests before posting.
            const Streaming::StreamStopRequest lStopRequest(this, 0.0f);
            const Streaming::StreamRequest lRequest(this, muPriority, 0.1f); // 0x820ABB14
            lpStreamingStateManager->PostStreamRequest(lStopRequest);
            lpStreamingStateManager->PostStreamRequest(lRequest);
            mbInternalPause = false;
            SetSongQueued(false);
            mu8OutputSlot = mu8QueuedOutputSlot;
            meMusicState = E_MUSIC_STATE_PLAYING;
        }
        break;
    case E_MUSIC_STATE_PLAYING:
        break;
    case E_MUSIC_STATE_START_FADE_OUT:
        mfTimeThroughFade = 0.0f;
        meMusicState = E_MUSIC_STATE_FADING_OUT;
        break;
    case E_MUSIC_STATE_FADING_OUT:
        mfTimeThroughFade += lf32TimeStep;
        if (mfTimeThroughFade >= mfFadeTime)
        {
            const Streaming::StreamStopRequest lStopRequest(this, 0.0f);
            lpStreamingStateManager->PostStreamRequest(lStopRequest);
            meMusicState = E_MUSIC_STATE_NOT_PLAYING;
        }
        break;
    case E_MUSIC_STATE_FADING_TO_PAUSE:
        mfTimeThroughFade += lf32TimeStep;
        if (mfTimeThroughFade >= mfFadeTime)
        {
            mbInternalPause = true;
            meMusicState = E_MUSIC_STATE_PLAYING;
        }
        break;
    }
}

void MusicStream::SetSongQueued(bool abSongQueued)
{
    CGS_ASSERT_AT(abSongQueued != mbSongQueued,
        "lbSongQueued != mbSongQueued",
            "..\\..\\..\\GameSource\\Sound/Global/BrnMusicEffect.h", 1080 /* ARTIST 0x8268323C */);

    mbSongQueued = abSongQueued;
}

const CgsSound::Logic::VoiceWrapper::CreateParams& MusicStream::GetCreateParams() const
{
    return mParams;
}

// @ 0x826BB6F0 (DWARF BrnMusicEffect.cpp:243).
void MusicStream::UpdateVoiceParams(CgsSound::Logic::VoiceWrapper& lVoice, f32 lfStreamGain, f32 lfElapsedTime)
{
    using namespace ParameterIndexes::MusicFiltVoiceSpec;
    using namespace SendIndexes::MusicFiltVoiceSpec;

    meVoiceWrapperUpdateStage.Update(lVoice.GetUpdateStage());

    lVoice.SetParameter(1, ( mbStreamPaused || mbInternalPause ) ? 1.0f : 0.0f, gaMusicFiltVoiceSpecParameterNames[1]);
    lVoice.SetParameter(2, mfStreamHighPassFreq, gaMusicFiltVoiceSpecParameterNames[2]);
    lVoice.SetParameter(3, KF_MUSIC_HIGH_PASS_ORDER, gaMusicFiltVoiceSpecParameterNames[3]);
    lVoice.SetParameter(4, KF_MUSIC_HIGH_PASS_Q, gaMusicFiltVoiceSpecParameterNames[4]);
    if (mfStreamLowPassFreq < KF_MIN_LPF_FREQ)
    {
        mfStreamLowPassFreq = KF_MIN_LPF_FREQ;
    }
    lVoice.SetParameter(5, mfStreamLowPassFreq, gaMusicFiltVoiceSpecParameterNames[5]);
    lVoice.SetParameter(6, KF_MUSIC_LOW_PASS_ORDER, gaMusicFiltVoiceSpecParameterNames[6]);
    lVoice.SetParameter(7, KF_MUSIC_LOW_PASS_Q, gaMusicFiltVoiceSpecParameterNames[7]);

    f32 lfVolume = mfStreamVolume;   // :268
    const bool lbIsFading = meMusicState == E_MUSIC_STATE_FADING_OUT || meMusicState == E_MUSIC_STATE_FADING_TO_PAUSE;   // :270
    if (lbIsFading && !rw::math::fpu::IsZero(mfFadeTime))
    {
        const f32 lfNormalisedFadeTime = 1.0f - rw::math::fpu::Clamp(mfTimeThroughFade / mfFadeTime, 0.0f, 1.0f);   // :274
        lfVolume *= CgsSound::Utils::Curve::GetOutput(lfNormalisedFadeTime, CgsSound::Utils::Curve::E_ONE_MINUS_EQPWR);
    }
    lVoice.SetGain(0, lfVolume * lfStreamGain, gaMusicFiltVoiceSpecSendNames[0]);
}

void MusicStream::StreamStopped()
{
    // ARTIST 0x82687370: the state is cleared only while a stream is in one of the four running states
    // (beq 1 / 2 / 3, bnelr 4; any other state, including E_MUSIC_STATE_NOT_PLAYING, leaves it).
    if (meMusicState == E_MUSIC_STATE_PLAYING || meMusicState == E_MUSIC_STATE_START_FADE_OUT || meMusicState == E_MUSIC_STATE_FADING_OUT || meMusicState == E_MUSIC_STATE_FADING_TO_PAUSE)
    {
        meMusicState = E_MUSIC_STATE_NOT_PLAYING;
    }
}

} // namespace Logic
} // namespace BrnSound
