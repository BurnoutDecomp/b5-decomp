// ============================================================================
// SDKs/EATech/include/snd/sndaemssampleplayer.cpp
//
// Snd9::AemsStandardSamplePlayer bodies. Reconstructed from BURNOUT_X360_ARTIST.XEX;
// the PowerPC asm is authoritative for every offset, width and side-effect. No
// LegacySrc source and no DecFIGS DWARF exist for this TU.
//   Snd9::AemsStandardSamplePlayer::AemsStandardSamplePlayer  @ 0x82B71C70
//   Snd9::AemsStandardSamplePlayer::Release                   @ 0x82B723C8
//   Snd9::AemsStandardSamplePlayer::Unpause                   @ 0x82B720D8
//   Snd9::AemsStandardSamplePlayer::SetInput                  @ 0x82B71D10
//   Snd9::AemsStandardSamplePlayer::SetAzimuth                @ 0x82B71E98
//   Snd9::AemsStandardSamplePlayer::GetOutputs
//
// The `_savegprlr_NN` / `_restgprlr_NN` calls in the pseudocode are the compiler's
// register save/restore prologue/epilogue helpers -- not source-level calls -- so
// they are dropped. System::spInstance (ARTIST 0x83271928) is the shared rwaudio System singleton (same global
// reached by sndaems.cpp / PlugIn.cpp / Decoder.cpp), the allocator Release frees the
// player block back through.
//
// The Snd9::IAemsSamplePlayer control-surface methods are declared `void` (their base
// pure-virtuals return void); the Hex-Rays "int __fastcall ... return result" is the
// PPC r3 pass-through artefact and is dropped.
//
// ============================================================================

#include "SDKs/EATech/include/snd/sndaemssampleplayer.h"

#include "rw/audio/core/Voice.h"  // rw::audio::core::Voice::Release
#include "rw/audio/core/PlugIn.h" // rw::audio::core::PlugIn::SetAttribute, System::Free
#include "rw/audio/core/plugins/SndPlayer1.h" // SndPlayer1 sample-position attribute

namespace Snd9
{

// ----------------------------------------------------------------------------
// Snd9::AemsStandardSamplePlayer::AemsStandardSamplePlayer @ 0x82B71C70
// ----------------------------------------------------------------------------
AemsStandardSamplePlayer::AemsStandardSamplePlayer()
{
    // The vtable store (X360: *this = off_8214B310) is emitted by the compiler as part
    // of constructing this polymorphic class; only the member init sequence is written.
    // ARTIST 0x82B71CD8..0x82B71D04 stores the two five-entry arrays one after the other, fully unrolled, behind the
    // scalar members: one loop per array, in the PDB's declaration order, after the counts.
    mpVoice     = 0;
    mpSndPlayer = 0;
    mpResample  = 0;
    mpHighPass  = 0;
    mpLowPass   = 0;
    mpSendWet   = 0;
    mpGain      = 0;
    mPitch           = 1.0f;
    mVol             = 1.0f;
    mDryLevel        = 1.0f;
    mWetLevel        = 0.0f;
    mRequestHandle   = -1.0f;
    mSampleLength    = 0.0;
    mPauseState      = PAUSESTATE_UNPAUSED;
    mNumChannels     = 0;
    mNumPannerVoices = 0;
    for (u32 luVoice = 0; luVoice < 5; ++luVoice) // mpPannerVoice[5]
    {
        mpPannerVoice[luVoice] = 0;
    }
    for (u32 luVoice = 0; luVoice < 5; ++luVoice) // mpPan2D[5]
    {
        mpPan2D[luVoice] = 0;
    }
}

// ARTIST 0x82B72380. The base destructor restores the interface vtable.
AemsStandardSamplePlayer::~AemsStandardSamplePlayer()
{
}

// ----------------------------------------------------------------------------
// Snd9::AemsStandardSamplePlayer::Release @ 0x82B723C8
// ----------------------------------------------------------------------------
void AemsStandardSamplePlayer::Release()
{
    if (mpVoice)
    {
        rw::audio::core::Voice::Release(mpVoice);
    }

    // Release the per-channel panner voices only when more than one is present.
    if (mNumPannerVoices > 1u)
    {
        for (int liVoice = 0; liVoice < mNumPannerVoices; ++liVoice)
        {
            if (mpPannerVoice[liVoice])
            {
                rw::audio::core::Voice::Release(mpPannerVoice[liVoice]);
            }
        }
    }

    rw::audio::core::System::GetInstance()->Free(this, 0);
}

// ARTIST 0x82B72060
void AemsStandardSamplePlayer::Pause()
{
    rw::audio::core::PlugIn::SetAttribute(mpGain, 0, 0.0f);
    if (mpSendWet)
        rw::audio::core::PlugIn::SetAttribute(mpSendWet, 0, 0.0f);
    rw::audio::core::PlugIn::SetAttribute(mpResample, 0, 0.0f);
    mPauseState = PAUSESTATE_PAUSED;
}

// ----------------------------------------------------------------------------
// Snd9::AemsStandardSamplePlayer::Unpause @ 0x82B720D8
// ----------------------------------------------------------------------------
void AemsStandardSamplePlayer::Unpause()
{
    // Restore the dry (gain) and wet (send) levels scaled by the master volume, and the
    // pitch on the resample stage; then clear the paused flag. mpGain / mpResample are
    // assumed present (the asm writes them unconditionally); only mpSendWet is guarded.
    rw::audio::core::PlugIn::SetAttribute(mpGain, 0, mDryLevel * mVol);
    if (mpSendWet)
    {
        rw::audio::core::PlugIn::SetAttribute(mpSendWet, 0, mWetLevel * mVol);
    }
    rw::audio::core::PlugIn::SetAttribute(mpResample, 0, mPitch);
    mPauseState = PAUSESTATE_UNPAUSED;
}

// ----------------------------------------------------------------------------
// Snd9::AemsStandardSamplePlayer::SetInput @ 0x82B71D10
// ----------------------------------------------------------------------------
void AemsStandardSamplePlayer::SetInput(InputSelector aeSelector, int aiValue)
{
    switch (aeSelector)
    {
    case PLAYER_INPUT_PITCHMULT: // 0 -> resample stage, 1/4096 scale (unconditional)
        rw::audio::core::PlugIn::SetAttribute(
            mpResample, 0, static_cast<f32>(aiValue) * (1.0f / 4096.0f));
        break;

    case PLAYER_INPUT_VOL: // 2 -> master volume; re-drive gain (dry) and send (wet)
        mVol = static_cast<f32>(aiValue) * (1.0f / 32767.0f);
        if (mpGain)
        {
            rw::audio::core::PlugIn::SetAttribute(mpGain, 0, mDryLevel * mVol);
        }
        if (mpSendWet)
        {
            rw::audio::core::PlugIn::SetAttribute(mpSendWet, 0, mWetLevel * mVol);
        }
        break;

    case PLAYER_INPUT_FXWET0: // 5 -> wet level; re-drive the send stage
        mWetLevel = static_cast<f32>(aiValue) * (1.0f / 32767.0f);
        if (mpSendWet)
        {
            rw::audio::core::PlugIn::SetAttribute(mpSendWet, 0, mVol * mWetLevel);
        }
        break;

    case PLAYER_INPUT_LOWPASS: // 6 -> low-pass stage, raw (unscaled) value
        if (mpLowPass)
        {
            rw::audio::core::PlugIn::SetAttribute(mpLowPass, 0, static_cast<f32>(aiValue));
        }
        break;

    case PLAYER_INPUT_HIGHPASS: // 7 -> high-pass stage, raw (unscaled) value
        if (mpHighPass)
        {
            rw::audio::core::PlugIn::SetAttribute(mpHighPass, 0, static_cast<f32>(aiValue));
        }
        break;

    case PLAYER_INPUT_DRYLEVEL: // 8 -> dry level; re-drive the gain stage
        mDryLevel = static_cast<f32>(aiValue) * (1.0f / 32767.0f);
        if (mpGain)
        {
            rw::audio::core::PlugIn::SetAttribute(mpGain, 0, mVol * mDryLevel);
        }
        break;

    default:
        // TIMEMULT (1), AZIMUTH (3), ELEVATION (4) and any user selector: no-op here.
        break;
    }
}

// ----------------------------------------------------------------------------
// Snd9::AemsStandardSamplePlayer::SetAzimuth @ 0x82B71E98
// ----------------------------------------------------------------------------
void AemsStandardSamplePlayer::SetAzimuth(int aiAzimuth, int* apLegacyAzimuths)
{
    // apLegacyAzimuths is an external (serialised) azimuth table walked with a
    // data-driven base: the first sample for this player sits at a 24-byte-strided
    // block offset (mNumChannels), after which the per-voice azimuths are packed
    // consecutively (4-byte ints). Raw pointer walk over external data is intended.
    const int* lpAzimuth = reinterpret_cast<const int*>(
        reinterpret_cast<char*>(apLegacyAzimuths) + 24 * mNumChannels - 24);

    int liVoices = mNumPannerVoices;
    if (liVoices > 0)
    {
        rw::audio::core::PlugIn* const* lppPan = mpPan2D;
        do
        {
            const int liAzimuth = (*lpAzimuth + aiAzimuth) & 0xFFFF;
            rw::audio::core::PlugIn::SetAttribute(
                *lppPan, 0, static_cast<f32>(liAzimuth) * (180.0f / 32768.0f));
            ++lpAzimuth;
            ++lppPan;
        } while (--liVoices);
    }
}

// ----------------------------------------------------------------------------
// Snd9::AemsStandardSamplePlayer::GetOutputs
//
// Output 0 is "still playing", output 1 the remaining time and output 2 the elapsed
// time, both in milliseconds. Every requested output starts at 0 and stays there once
// the main voice or any panner voice (multi-voice players only) has been expelled
// (voice state 2). Until the sample player's current request handle (attribute 0)
// reaches the start threshold nothing has played: elapsed is 0 and the whole sample
// length remains. After that the elapsed time is the player's sample-position
// attribute. The player's own sample-length attribute is read alongside but the
// remaining time is taken from the length cached at play time.
// ----------------------------------------------------------------------------
void AemsStandardSamplePlayer::GetOutputs(int aiNumOutputs, int* apValues)
{
    for (int liOutput = 0; liOutput < aiNumOutputs; ++liOutput)
    {
        apValues[liOutput] = 0;
    }

    if (mpVoice->mucState == 2)
    {
        return;
    }
    if (mNumPannerVoices > 1u)
    {
        for (int liVoice = 0; liVoice < mNumPannerVoices; ++liVoice)
        {
            if (mpPannerVoice[liVoice]->mucState == 2)
            {
                return;
            }
        }
    }

    apValues[0] = 1;

    f32 lfCurrentRequest;
    mpSndPlayer->GetAttribute(0, &lfCurrentRequest);

    if (lfCurrentRequest < mRequestHandle)
    {
        apValues[2] = 0;
        apValues[1] = static_cast<int>(mSampleLength * 1000.0);
    }
    else
    {
        double ldPosition;
        double ldSampleLength;
        mpSndPlayer->GetAttribute(rw::audio::core::SndPlayer1::ATTRIBUTE_GETSAMPLEPOSITION, &ldPosition);
        mpSndPlayer->GetAttribute(rw::audio::core::SndPlayer1::ATTRIBUTE_GETSAMPLELENGTH, &ldSampleLength);
        apValues[2] = static_cast<int>(ldPosition * 1000.0);
        apValues[1] = static_cast<int>((mSampleLength - ldPosition) * 1000.0);
    }
}

} // namespace Snd9
