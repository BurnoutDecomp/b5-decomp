#pragma once

// =====================================================================================
// rw::audio::core::CompressorLimiter1 -- the shared envelope/gain engine behind the
// Compressor1 and Limiter1 audio plug-ins (both call Configure/ClearBuffer/Process).
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX (PowerPC); the asm
// is authoritative for every member offset. No DecFIGS DWARF exists, so each offset below is
// grounded directly in the disassembly of Configure @0x82B67188 and ClearBuffer @0x82B671F0.
//
// Lowercase rw::audio:: namespaces match the third-party middleware API.
//
// FLAG (rwaudio PDB reconcile 2026-06-27): names/types reconciled against the
// X360 audio PDB (class rw::audio::core::CompressorLimiter1,
// sizeof=80 incl. 3 tail-pad bytes). Field order and all +0xNN offsets MATCH the
// X360 ARTIST layout, so this is match-reconciled. Notable corrections the asm guess
// got semantically wrong: +0x34 was guessed "ratio" but is mThresholdOff; +0x38 was
// "makeup gain" but is mCompExponent; the two coeffs at +0x44/+0x48 are the
// compressor-exponent step values; the +0x4C flag is mGroupChannels (channel link).
// The +0x00 scratch is a History[6] array (per-channel {lpfDelay1, compExponentCurrent}),
// not a flat f32[12] -- same 48 bytes, retyped to the PDB nested struct.
// =====================================================================================

#include "types.hpp" // f32, s32, u32, u8
#include <xtl.h>     // XMemSet (the constructor's clear)

namespace rw
{
namespace audio
{
namespace core
{

// The per-block audio process context passed to Process (defined in Iir2Filters.h). Only a
// pointer is needed here, so forward-declare it to avoid the include cascade.
class Mixer;                             // the stage process context (unified; Mixer.h)
typedef Mixer AudioProcessContext;

// -------------------------------------------------------------------------------------
// CompressorLimiter1
//
// The leading +0x00..+0x2F span is the per-channel envelope/gain scratch the Process
// kernel reads and writes (ClearBuffer zeroes exactly 0x30 bytes of it). The config
// block starts at +0x30:
//   +0x00..+0x2F  mChannelHistory[6] (48 bytes; per-channel History working state,
//                                     zeroed by ClearBuffer)
//   +0x30  mThresholdOn        (f32, Configure a2 -> on threshold)
//   +0x34  mThresholdOff       (f32, Configure a3 -> off threshold)
//   +0x38  mCompExponent       (f32, Configure a4 -> the compressor exponent / numerator
//                                    of both step constants)
//   +0x3C  mAttackSamples      (s32, Configure a5 -> attack length in samples)
//   +0x40  mReleaseSamples     (s32, Configure a6 -> release length in samples)
//   +0x44  mCompExponentStepOn (f32 = mCompExponent / mAttackSamples)
//   +0x48  mCompExponentStepOff(f32 = mCompExponent / mReleaseSamples)
//   +0x4C  mGroupChannels      (u8  = (Configure a7 != 0); the "linked channels" flag the
//                                    Process kernel tests at +76)
// (PDB sizeof=80 incl. 3 tail-pad bytes; the named fields span +0x00..+0x4C.)
// -------------------------------------------------------------------------------------
class CompressorLimiter1
{
public:
    // PDB-confirmed: per-channel envelope/gain history (mChannelHistory[6], 8 bytes each).
    struct History
    {
        f32 lpfDelay1;            // +0x00
        f32 compExponentCurrent;  // +0x04
    };

    // The SDK declares a default constructor (reference private/compressorlimiter1.h:24); the PS3
    // build's (C1/C2, DecFIGS 0xE2E9D4) zeroes the same 48 bytes ClearBuffer does. ARTIST has no
    // out-of-line copy and inlines it, as XMemSet(+0x40, 0, 0x30), into PlugIn::Initialize<Limiter1>
    // 0x82BA143C..0x82BA1454 (and Initialize<Compressor1> 0x82BA12A0) in the plug-ins object, so
    // Burnout's header carried its body.
    CompressorLimiter1()
    {
        XMemSet(mChannelHistory, 0, sizeof(mChannelHistory));
    }

    // @0x82B671F0 -- zero the 48-byte per-channel envelope/gain scratch.
    void ClearBuffer();

    // @0x82B67188 -- store the two thresholds and the compressor exponent, the attack/release
    // lengths and their derived per-sample step coefficients, plus the channel-link flag.
    //
    // ABI CORRECTED (phase E 2026-08-28, decode report limiter1_configure_decode_codex.md):
    // the former `u32 a8, u32 a9, u8 a10` tail was a Hex-Rays artifact. The callee reads
    // exactly r3/f1/f2/f3/r7/r8/r9 -- the FP arguments occupy ABI positions 2..4, which is
    // why the three integers land in r7..r9 and IDA invented phantom slots for r4..r6. No
    // caller (Limiter1::Configure @0x82B97AB0, Compressor1::Configure @0x82B96B28) prepares
    // an r10 or a stack tail argument. Parameter names are the members each one is stored to.
    void Configure(f32 thresholdOn, f32 thresholdOff, f32 compExponent,
                   s32 attackSamples, s32 releaseSamples, bool groupChannels);

    // @0x82B64DB0 -- the per-block envelope follower and gain curve over 256 samples, then the gains
    // applied from the source buffer to the destination buffer and the buffer swap.
    void Process(Mixer *pMixer, int numChannels);

    History mChannelHistory[6];  // +0x00..+0x2F (48 bytes)
    f32 mThresholdOn;            // +0x30
    f32 mThresholdOff;           // +0x34
    f32 mCompExponent;           // +0x38
    s32 mAttackSamples;          // +0x3C
    s32 mReleaseSamples;         // +0x40
    f32 mCompExponentStepOn;     // +0x44
    f32 mCompExponentStepOff;    // +0x48
    u8  mGroupChannels;          // +0x4C

private:
    static const f32 mLpfPole;   // 0x8214AF04

    // One-pole low-pass of the absolute input (audio debug data; ARTIST expands every call). The
    // 1e-18 bias (0x8214B108) keeps the filter state away from denormals.
    f32 FilterAbsSignal(f32 currentInput, f32 filteredAbsSignal)
    {
        return static_cast<f32>(__fabs(currentInput)) * (1.0f - mLpfPole) + filteredAbsSignal * mLpfPole + 1.0e-18f;
    }

    // Steps the exponent towards the attack target above the on threshold, back to zero below the
    // off threshold, and holds it in between (audio debug data; ARTIST expands every call).
    f32 CalcExponent(f32 currentExponent, f32 filteredAbsSignal)
    {
        // Six differences, three selections, the result, then the return: the form that gives the PDB's lines (465, 466, 468).
        const f64 attackTest = currentExponent - mCompExponent;
        const f64 attackExponent = currentExponent + mCompExponentStepOn;
        const f64 onTest = filteredAbsSignal - mThresholdOn;
        const f64 releaseExponent = currentExponent - mCompExponentStepOff;
        const f64 releaseTest = mCompExponentStepOff - currentExponent;
        const f64 offTest = mThresholdOff - filteredAbsSignal;
        const f64 attack = __fsel(attackTest, attackExponent, currentExponent);
        const f64 release = __fsel(releaseTest, releaseExponent, 0.0);
        const f64 hold = __fsel(offTest, release, currentExponent);
        const f64 result = __fsel(onTest, attack, hold);
        return static_cast<f32>(result);
    }
};

// Rounds half away from zero. The audio PDB's line table gives each rounding in Compressor1::Configure and
// Limiter1::Configure one source line (limiter1process.cpp 111 and 112), so it is an inline function; no
// build gives its name.
inline s32 RoundHalfAwayFromZero(f32 afValue)
{
    s32 result;
    if (afValue >= 0.0f)
        result = static_cast<s32>(afValue + 0.5f);
    else
        result = static_cast<s32>(afValue - 0.5f);
    return result;
}

} // namespace core
} // namespace audio
} // namespace rw
