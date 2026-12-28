// =====================================================================================
// rw::audio::core::SinePlayer -- the sine-tone generator source plug-in bodies.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (PowerPC); the asm is authoritative for every
// store and branch. See plugins/SinePlayer.h for the layout and the per-function X360
// addresses. The synthesis maths is scalar (fdivs/fmuls/fadds/fsubs plus the XDK `sin`); the
// 2pi / 1.0 / 0.0 immediates are plain literals (ARTIST loads them from the shared literal pool,
// 0x82001C94 / 0x82001C98 / 0x82001CC0).
// =====================================================================================

#include "rw/audio/core/plugins/SinePlayer.h"

#include <cmath> // std::sin (the X360 `sin` libc call)
#include <cstddef> // offsetof

namespace rw
{
namespace audio
{
namespace core
{

// GetSize @0x82B98308 -- the plug-in instance footprint: li r3, 0x48.
unsigned int SinePlayer::GetSize(PlugInConfig *)
{
    return sizeof(SinePlayer);
}

// ---------------------------------------------------------------------------
// CreateInstance @0x82BA3FB8 -- PlugIn::Initialize<SinePlayer> (the null-checked placement
// construction, which installs the vtable, then points the base attribute pointer at mAttribute)
// inlined, then the angle, the frequency attribute and the playing flag cleared; returns true.
// ---------------------------------------------------------------------------
bool SinePlayer::CreateInstance(PlugIn *pPlugIn, void * /*pConstructorParams*/)
{
    SinePlayer *pSinePlayer = static_cast<SinePlayer *>(pPlugIn);
    Initialize(pSinePlayer, reinterpret_cast<uintptr_t>(pSinePlayer->mAttribute) - reinterpret_cast<uintptr_t>(pSinePlayer));
    pSinePlayer->mAngle = 0.0f;
    pSinePlayer->mAttribute[ATTRIBUTE_SETFREQUENCY].f32 = 0.0f;
    pSinePlayer->mPlaying = false;
    return true;
}

// ---------------------------------------------------------------------------
// PlayHandler @0x82B9B900 -- replay of a queued Play command. Latch the command's start
// time and raise the playing flag; return the command record size (the ring advance).
// ---------------------------------------------------------------------------
int SinePlayer::PlayHandler(Command *pCommand)
{
    PlayCommand *pPlayCommand = static_cast<PlayCommand *>(pCommand);
    SinePlayer *self = static_cast<SinePlayer *>(pCommand->pObject); // *(a1 + 4)
    self->mStartTime = pPlayCommand->startTime; // stfd f0, 0x28 (double from *(a1 + 8))
    self->mPlaying = true;                      // stb 1, 0x3C
    return sizeof(PlayCommand);                 // li r3, 0x10
}

// ---------------------------------------------------------------------------
// StopHandler @0x82B9B920 -- replay of a queued Stop command. Clear the target's playing
// flag; return the command record size (the ring advance).
// ---------------------------------------------------------------------------
int SinePlayer::StopHandler(Command *pCom)
{
    static_cast<SinePlayer *>(pCom->pObject)->mPlaying = false; // stb 0, 0x3C
    return sizeof(Command);                                      // li r3, 8
}

// ---------------------------------------------------------------------------
// PreProcess @0x82B9B938 -- stow the requested sample count (the 4th argument). Returns 0.
// ---------------------------------------------------------------------------
int SinePlayer::PreProcess(PlugIn *pPlugInLs, Mixer * /*pMixer*/, bool /*discontinuity*/, int outputSamplesRequested)
{
    static_cast<SinePlayer *>(pPlugInLs)->mOutputSamplesRequested = outputSamplesRequested; // stw r6, 0x40
    return 0;
}

// ---------------------------------------------------------------------------
// Process @0x82B9B948 -- per-frame entry. First publish this frame's descriptor into the
// mixer (sample count / channel count / sample rate). If not playing, report unavailable.
// Otherwise synthesise one output sample per requested sample: samples whose stream time
// precedes the scheduled start time are written as silence, the rest carry the running
// angle's sine (written to every channel). The angle advances by (rate/sampleRate)*freq*2pi
// per sample and wraps at 2pi. Finally ping-pong the mixer's src/dst buffer slots.
// ---------------------------------------------------------------------------
BufferStatus SinePlayer::Process(PlugIn *pPlugInLs, Mixer *pMixer, bool /*discontinuity*/)
{
    SinePlayer *self = static_cast<SinePlayer *>(pPlugInLs);

    // Publish this frame's descriptor into the mixer (before the playing gate).
    pMixer->mNumSamples = self->mOutputSamplesRequested; // +0x30020
    pMixer->mbChannelCount = self->GetOutputChannels();      // +0x3002C
    pMixer->mfSampleRate = pMixer->mpFormat->mfSampleRate; // +0x30024 = *(format + 0x0C)

    SampleBuffer *pDst = pMixer->mpDstBuffer; // *(mixer + 0x30010), loaded before the playing gate (0x82B9B9A0)

    if (!self->mPlaying) // +0x3C
        return BUFFERSTATUS_UNAVAILABLE;

    // Per-sample angle increment: (rateScale / sampleRate) * frequency * 2pi.
    const f32 angleIncrement =
        ((pMixer->mfResampleGain / pMixer->mpFormat->mfSampleRate) * self->mAttribute[ATTRIBUTE_SETFREQUENCY].f32) *
        6.2831855f;

    for (int sample = 0; sample < self->mOutputSamplesRequested; ++sample)
    {
        // Stream time of this output sample.
        const f64 sampleTime = ((1.0f / pMixer->mpFormat->mfSampleRate) * static_cast<f32>(sample)) + pMixer->mdStreamTime;

        if (sampleTime >= self->mStartTime) // +0x28
        {
            // Emit the current angle's sine into every channel.
            for (u32 channel = 0; channel < self->GetOutputChannels(); ++channel)
            {
                f32 *pChannel = pDst->mpSamples + pDst->muStride * channel;
                pChannel[sample] = static_cast<f32>(std::sin(self->mAngle));
            }
        }
        else
        {
            // Not started yet: write silence to every channel.
            for (u32 channel = 0; channel < self->GetOutputChannels(); ++channel)
                pDst->mpSamples[pDst->muStride * channel + sample] = 0.0f;
        }

        // Advance and wrap the angle accumulator.
        self->mAngle += angleIncrement;
        if (self->mAngle >= 6.2831855f)
            self->mAngle -= 6.2831855f;
    }

    // Ping-pong the src/dst buffer slots for the next stage (src <- old dst, dst <- old src).
    pMixer->SwapBuffers();
    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
