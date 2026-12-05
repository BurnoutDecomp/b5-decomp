#ifndef SDKS_EATECH_SND_SNDAEMSSAMPLEPLAYER_H
#define SDKS_EATECH_SND_SNDAEMSSAMPLEPLAYER_H

#include "types.hpp"

#include "SDKs/EATech/include/snd/sndo.h" // Snd9::IAemsSamplePlayer, IAemsSamplePlayerFactory (the base interfaces)

// ============================================================================
// SDKs/EATech/include/snd/sndaemssampleplayer.h
//   (Snd9::AemsStandardSamplePlayer and Snd9::AemsStandardSamplePlayerFactory home)
//
// EATech "Snd9" AEMS standard sample player: the middleware's own concrete
// implementation of Snd9::IAemsSamplePlayer (sndo.h), sibling of the game's
// CgsSound::Playback::AemsRWSamplePlayer. It wraps a main rw::audio::core::Voice
// plus its plug-in chain -- a sample-player source stage (mpSndPlayer), a resample
// (pitch) stage, low/high-pass stages, a wet-send stage and a gain stage -- and
// optionally an array of per-channel panner voices with a matching Pan2D plug-in
// array. The Snd9 sample-player control surface (Release / Unpause / SetInput /
// SetAzimuth / GetOutputs) is routed onto those plug-ins.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (PowerPC); the asm is authoritative
// for every offset, width and side-effect. The member names, the PauseState enum and
// the declaration order are the X360 audio PDB's (Snd9::AemsStandardSamplePlayer,
// sizeof 112; Snd9::AemsStandardSamplePlayerFactory, sizeof 4); the game's own
// CgsSound::Playback::AemsRWSamplePlayer declares the same member block in DWARF
// (CgsAemsInterfaceImplementation.h:141..:174). `Snd9`/`Aems` are an EATech vendor
// boundary, so those identifiers are preserved verbatim per the naming convention.
//   Snd9::AemsStandardSamplePlayer::AemsStandardSamplePlayer  @ 0x82B71C70
//   Snd9::AemsStandardSamplePlayer::Release                   @ 0x82B723C8
//   Snd9::AemsStandardSamplePlayer::Pause                     @ 0x82B72060
//   Snd9::AemsStandardSamplePlayer::Unpause                   @ 0x82B720D8
//   Snd9::AemsStandardSamplePlayer::SetInput                  @ 0x82B71D10
//   Snd9::AemsStandardSamplePlayer::SetAzimuth                @ 0x82B71E98
//   Snd9::AemsStandardSamplePlayer::GetOutputs                @ 0x82B71F20
//   Snd9::AemsStandardSamplePlayerFactory::CreateInstance     @ 0x82B72448
//   Snd9::AemsStandardSamplePlayerFactory::Release            @ 0x82B72150
//
// LAYOUT: the +0xNN annotations are the X360 (32-bit-pointer) offsets proven by the
// ctor/method asm and the PDB; pointer members are declared with the host's pointer
// width, so only member ORDER is load-bearing here (no offset asserts on the
// pointer-bearing tail -- same rule sndaems.h / sndhal.h use).
//
// ============================================================================

namespace rw
{
namespace audio
{
namespace core
{
    class Voice;   // rw::audio::core mixing voice (pointer members only; full home Voice.h)
    class PlugIn;  // rw::audio::core processing-graph node (pointer members only; full home PlugIn.h)
}
}
}

namespace Snd9
{

// The EATech AEMS standard sample player. Concrete IAemsSamplePlayer backend.
struct AemsStandardSamplePlayer : public Snd9::IAemsSamplePlayer
{
    // The PDB's `static const unsigned char MAX_SAMPLE_CHANNELS` (the sample-channel limit of a player: a six-channel
    // sample is played through five panner voices, as CreateInstance's mNumChannels == 6 arm shows). The game's twin
    // declares it the same way (CgsAemsInterfaceImplementation.h:141, value 6).
    static const unsigned char MAX_SAMPLE_CHANNELS = 6;

    enum PauseState
    {
        PAUSESTATE_UNPAUSED = 0,
        PAUSESTATE_PAUSED = 1
    };

    // @ 0x82B71C70. Default-construct: install the vtable (compiler-emitted), null every
    // plug-in / voice pointer, and seed the gain/level defaults (pitch/vol/dry = 1.0,
    // wet = 0.0, request handle = -1.0, length = 0.0, unpaused, 0 channels, 0 panner voices).
    AemsStandardSamplePlayer();

    // ARTIST 0x82B72380 restores the IAemsSamplePlayer vtable before deletion.
    virtual ~AemsStandardSamplePlayer();

    // ---- Snd9::IAemsSamplePlayer control surface ----
    virtual void Release();                                       // @ 0x82B723C8
    virtual void Pause();                                         // @ 0x82B72060
    virtual void Unpause();                                       // @ 0x82B720D8
    virtual void SetInput(InputSelector aeSelector, int aiValue); // @ 0x82B71D10
    virtual void SetAzimuth(int aiAzimuth, int* apLegacyAzimuths); // @ 0x82B71E98
    virtual void GetOutputs(int aiNumOutputs, int* apValues);     // @ 0x82B71F20

    // ---- layout (PDB names; X360 offsets documentary) ----
    rw::audio::core::Voice*  mpVoice;                        // +0x04  main mixing voice
    rw::audio::core::PlugIn* mpSndPlayer;                    // +0x08  sample-player source stage
    rw::audio::core::PlugIn* mpResample;                     // +0x0C  resample (pitch) stage
    rw::audio::core::PlugIn* mpHighPass;                     // +0x10  high-pass stage
    rw::audio::core::PlugIn* mpLowPass;                      // +0x14  low-pass stage
    rw::audio::core::PlugIn* mpSendWet;                      // +0x18  wet-send stage
    rw::audio::core::PlugIn* mpGain;                         // +0x1C  gain (dry) stage
    rw::audio::core::Voice*  mpPannerVoice[5];               // +0x20  per-channel panner voices
    rw::audio::core::PlugIn* mpPan2D[5];                     // +0x34  per-channel Pan2D stages
    float  mPitch;                                           // +0x48  init 1.0
    float  mVol;                                             // +0x4C  master volume, init 1.0
    float  mDryLevel;                                        // +0x50  init 1.0
    float  mWetLevel;                                        // +0x54  init 0.0
    float  mRequestHandle;                                   // +0x58  the sample player's request handle, init -1.0
    // +0x5C  (4 bytes) padding to 8-byte-align the following double
    double mSampleLength;                                    // +0x60  total sample length (s), init 0.0
    PauseState mPauseState;                                  // +0x68  init PAUSESTATE_UNPAUSED
    unsigned char mNumChannels;                              // +0x6C  sample channel count (picks the legacy azimuth row)
    unsigned char mNumPannerVoices;                          // +0x6D  live panner-voice count
};

// The PDB's Snd9::AemsStandardSamplePlayerFactory: the default factory behind Snd9::Aems's sample-player factory
// pointer (gAemsStandardSamplePlayerFactory, ARTIST 0x82F87E60, vtable 0x8214B304: CreateInstance, Release, the
// scalar deleting destructor 0x82B6FC88). The PDB lists its constructor (24 B) and destructor (16 B) as inline.
class AemsStandardSamplePlayerFactory : public IAemsSamplePlayerFactory
{
public:
    AemsStandardSamplePlayerFactory() {}

    virtual IAemsSamplePlayer* CreateInstance(void* pRamSample, int samplePriority, const int* pSampleAzimuths,
                                              const char* pStreamFilePath, int streamFileOffset,
                                              const AemsPlayerInputAccessor* inputAccessor);
    virtual void Release();

    virtual ~AemsStandardSamplePlayerFactory() {}
};

} // namespace Snd9

#endif // SDKS_EATECH_SND_SNDAEMSSAMPLEPLAYER_H
