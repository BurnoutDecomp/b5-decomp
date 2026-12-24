// =====================================================================================
// rw::audio::core::Compressor1 bodies -- the "Compressor1" dynamics audio plug-in.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store/branch; the X360 audio PDB gives the class. See plugins/Compressor1.h for the
// layout, the HOST-LAYOUT RULE and the per-function X360 addresses.
//   GetSize                      @0x82B96B20 -- the instance footprint (console li r3, 0xC0)
//   Configure                    @0x82B96B28 -- store-for-store
//   CreateInstance               @0x82BA2408 -- store-for-store
//   Process                      @0x82B9D988 -- store-for-store
//   `scalar deleting destructor' @0x82BA1680 -- reinstalls base vtable, conditional free
//
// Configure was previously left BLOCKED on two claims, both of which the asm refutes:
//   (a) "sub_82C09970 has an unrecoverable register-level argument shape". It does not: the
//       call site @0x82B96BB8..0x82B96BD0 loads ONLY f1 = dbl_8202D7F8 (10.0) and
//       f2 = fmuls(mAttribute[ATTRIBUTE_SETTHRESHOLD].f32, flt_820047C8 = 0.05) -- no GPR is set for the call at all --
//       and sub_82C09970's own xrefs_from are _decomp / _d_inttype / _copysign / _get_exp /
//       _set_exp / log / _powhlp, with the symbol `pow` @0x82674CD0 among its callers. It is
//       the CRT pow(double,double); BrnMathUtils.cpp @0x82361600 already identifies it as such.
//       The call is therefore pow(10.0, threshold * 0.05f) -- the dB->linear conversion --
//       and 0x82B96BE0 `frsp f1, f1` narrows the result back to f32.
//   (b) "flt_82004FDC is un-recovered". It is not: dumped from the IDA database
//       (IDA Files/BURNOUT_X360_ARTIST.XEX.i64) it is 0x3F733333 == 0.949999988079071f, and
//       GPTriangle.cpp had already recovered the same rodata symbol as 0.94999999f.
// Every other constant in this body was dumped from the same database (see the K* block).
// It did not execute in the boot-trace milestone.
// =====================================================================================

#include "rw/audio/core/plugins/Compressor1.h"

#include <cmath>
#include <cstddef> // offsetof

namespace rw
{
namespace audio
{
namespace core
{

namespace
{
    // Rounds half away from zero. The audio PDB's line table gives each rounding in Configure one source line
    // (limiter1process.cpp 111 and 112, the same code), so it is an inline function; no build gives its name.
    s32 RoundHalfAwayFromZero(f32 afValue)
    {
        s32 result;
        if (afValue >= 0.0f)
            result = static_cast<s32>(afValue + 0.5f);
        else
            result = static_cast<s32>(afValue - 0.5f);
        return result;
    }
}

const f32 Compressor1::INIT_ATTACKTIME = 0.1f;   // 0x8215BF00
const f32 Compressor1::MAX_ATTACKTIME = 10.0f;   // 0x8215BF14
const f32 Compressor1::INIT_RELEASETIME = 0.5f;  // 0x82001DA0
const f32 Compressor1::MAX_RELEASETIME = 30.0f;  // 0x8215BF18

// -------------------------------------------------------------------------------------
// GetSize @0x82B96B20 -- the plug-in instance footprint.
//   li r3, 0xC0   ; 192, the CONSOLE sizeof (32-bit pointers in the PlugIn base)
//
// This is the plug-in descriptor's allocation-size slot (it has no bl xref of its own; the
// descriptor table is what reads it), so it must size the real object on THIS target. The
// embedded PlugInBaseView is pointer-bearing and widens on x64, so returning the console
// literal 192 would under-allocate every Compressor1 instance (measured host sizeof is 216 --
// a 24-byte shortfall). Host sizeof it is -- the same doctrine EaXmaDec_wG_02.cpp states for
// its own carve ("must agree with GetSize").
//
// FLAG (tree-wide, NOT fixed here): the sibling rwaudio plug-ins still return their console
// literals -- Delay 184, Limiter1 168, Pan2D 240, Pan2D1 440, Pause 0x40, ReverbModel1 1088,
// SinePlayer 72, VuMeter 336 -- and SinePlayer.cpp's GetSize comment cites "Compressor1::GetSize
// 192" as the family precedent, which this change makes stale. Those files are outside this TU;
// the family needs one sweep, and this note is the breadcrumb for it.
// -------------------------------------------------------------------------------------
int Compressor1::GetSize()
{
    return static_cast<int>(sizeof(Compressor1)); // X360: li r3, 0xC0 == 192
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82BA2408 -- placement-init a Compressor1 over `self`.
//
// PlugIn::Initialize<Compressor1>(self, 0x28) constructs the plug-in base and bases its
// attribute table at the first graph attribute (console self+0x28 == &mAttribute[ATTRIBUTE_SETTHRESHOLD].f32; the 0x28
// is a CONSOLE immediate, so the host form is the address-of, not the literal). The templated
// PlugIn::Initialize helper lives in another (separate) TU; its locally-observable effect
// (v-table install + attribute-base wiring) is reproduced inline here, exactly as the
// Limiter1 / Gain / Iir2* shapes do. FLAGGED: the real Initialize<T> also performs the base
// mpSystem/mpVoice wiring from the owning voice/factory.
//
// Then the compressor latches its five graph-attribute defaults, mirrors them into the
// "last-configured" snapshot block, seeds mLastSampleRate to 0 and clears the active flag.
// The store order below matches the asm. Returns 1.
// -------------------------------------------------------------------------------------
bool Compressor1::CreateInstance(PlugIn *instance, void * /*context*/)
{
    Compressor1 *self = static_cast<Compressor1 *>(instance);
    // Reference plugin.h:1776; ARTIST calls the out-of-line instance 0x82BA12A0 with r4 = 0x28.
    Initialize(self, offsetof(Compressor1, mAttribute));

    self->mAttribute[ATTRIBUTE_SETTHRESHOLD].f32 = INIT_THRESHOLD;
    self->mAttribute[ATTRIBUTE_SETRATIO].f32 = INIT_RATIO;
    self->mAttribute[ATTRIBUTE_SETATTACKTIME].f32 = INIT_ATTACKTIME;
    self->mAttribute[ATTRIBUTE_SETRELEASETIME].f32 = INIT_RELEASETIME;
    self->mAttribute[ATTRIBUTE_SETCHANNELMODE].f32 = 1.0f;
    self->mLastThreshold = INIT_THRESHOLD;
    self->mLastRatio = INIT_RATIO;
    self->mLastAttackTime = INIT_ATTACKTIME;
    self->mLastReleaseTime = INIT_RELEASETIME;
    self->mLastChannelMode = 1.0f;
    self->mLastSampleRate = 0.0f;
    self->mState = STATE_OFF;
    return true;
}

// -------------------------------------------------------------------------------------
// Configure @0x82B96B28 -- translate the five graph attributes into the engine's
// threshold/exponent/attack/release/link configuration.
//
// r3 = self, f1 = the output sample-rate (Hz); no other incoming argument register is read.
//
// ASM walk-through (0x82B96B28..0x82B96CAC):
//   0x82B96B4C..0x82B96B74  clamp mAttribute[ATTRIBUTE_SETATTACKTIME].f32  into [0.0, 10.0]  (flt_82001CC0 / flt_8215BF14)
//   0x82B96B78..0x82B96B9C  clamp mAttribute[ATTRIBUTE_SETRELEASETIME].f32 into [0.0, 30.0]  (flt_82001CC0 / flt_8215BF18)
//   0x82B96BA0..0x82B96BB4  clamp mAttribute[ATTRIBUTE_SETTHRESHOLD].f32 to >= -500.0    (flt_8217F31C)
//     -- all three clamps write BACK into the live attribute, which is why Process re-reads
//        the attributes when it refreshes its snapshot after this call.
//   0x82B96BB8..0x82B96BE0  f1 = frsp(pow(10.0, static_cast<f64>(mAttribute[ATTRIBUTE_SETTHRESHOLD].f32 * 0.05f)))  -- dB -> linear "on"
//                           threshold (sub_82C09970 == the CRT pow, see the header note).
//   0x82B96BD8/BF0/BF8      f3 = 1.0f / mAttribute[ATTRIBUTE_SETRATIO].f32 - 1.0f       (fdivs then fsubs)
//   0x82B96BFC/C04          f2 = thresholdOn * 0.95f         (flt_82004FDC)
//   0x82B96BE4..0x82B96C3C  r7 = round-half-away(sampleRate * mAttribute[ATTRIBUTE_SETATTACKTIME].f32), 0 mapped to 1
//                           (fadds/fsubs 0.5 chosen on the sign, then fctiwz = truncate)
//   0x82B96C40..0x82B96C74  r8 = round-half-away(mAttribute[ATTRIBUTE_SETRELEASETIME].f32 * sampleRate), 0 mapped to 1
//   0x82B96C78..0x82B96C88  r9 = (mAttribute[ATTRIBUTE_SETCHANNELMODE].f32 == 1.0f)
//   0x82B96C8C/C90          tail into CompressorLimiter1::Configure(self + 0x50, ...)
//
// ARGUMENT COUNT: the bl sets r3, f1, f2, f3, r7, r8, r9 and NOTHING else. Under the Xenon
// ABI each parameter owns one doubleword slot, so the three float args consume the r4/r5/r6
// slots and r7/r8/r9 are parameters 5/6/7 -- seven arguments total. The callee @0x82B67188
// confirms it: it reads exactly r3/f1/f2/f3/r7/r8/r9 and touches no further argument register.
// The a8/a9/a10 tail parameters that used to sit on the CompressorLimiter1::Configure
// declaration were Hex-Rays artifacts; the console leaves those slots UNSET and the callee
// never reads them. FIXED 2026-08-28 (phase E): the filed fix landed -- the three phantom
// parameters are GONE from CompressorLimiter1.h, and the inert `0, 0, 0` filler that used to
// pad this call site is retired with them. (The independent Limiter1::Configure decode
// reached the identical seven-argument conclusion from its own call site.)
//
// The audio PDB declares a void return.
// -------------------------------------------------------------------------------------
void Compressor1::Configure(f32 sampleRate)
{
    if (mAttribute[ATTRIBUTE_SETATTACKTIME].f32 < 0.0f)
        mAttribute[ATTRIBUTE_SETATTACKTIME].f32 = 0.0f;
    else if (mAttribute[ATTRIBUTE_SETATTACKTIME].f32 > MAX_ATTACKTIME)
        mAttribute[ATTRIBUTE_SETATTACKTIME].f32 = MAX_ATTACKTIME;

    if (mAttribute[ATTRIBUTE_SETRELEASETIME].f32 < 0.0f)
        mAttribute[ATTRIBUTE_SETRELEASETIME].f32 = 0.0f;
    else if (mAttribute[ATTRIBUTE_SETRELEASETIME].f32 > MAX_RELEASETIME)
        mAttribute[ATTRIBUTE_SETRELEASETIME].f32 = MAX_RELEASETIME;

    if (mAttribute[ATTRIBUTE_SETTHRESHOLD].f32 < MIN_THRESHOLD)
        mAttribute[ATTRIBUTE_SETTHRESHOLD].f32 = MIN_THRESHOLD;

    const f32 thresholdOn = static_cast<f32>(pow(10.0, static_cast<f64>(mAttribute[ATTRIBUTE_SETTHRESHOLD].f32 * 0.05f)));
    const f32 thresholdOff = thresholdOn * 0.95f;
    const f32 compExponent = 1.0f / mAttribute[ATTRIBUTE_SETRATIO].f32 - 1.0f;

    s32 attackSamples = RoundHalfAwayFromZero(sampleRate * mAttribute[ATTRIBUTE_SETATTACKTIME].f32);
    if (attackSamples == 0)
        attackSamples = 1;

    s32 releaseSamples = RoundHalfAwayFromZero(mAttribute[ATTRIBUTE_SETRELEASETIME].f32 * sampleRate);
    if (releaseSamples == 0)
        releaseSamples = 1;

    bool groupChannels;
    if (mAttribute[ATTRIBUTE_SETCHANNELMODE].f32 == 1.0f)
        groupChannels = true;
    else
        groupChannels = false;

    mCompressorLimiter1.Configure(thresholdOn, thresholdOff, compExponent, attackSamples, releaseSamples,
                                  groupChannels);
}

// -------------------------------------------------------------------------------------
// Process @0x82B9D988 -- per-block entry.
//
// If the compressor is effectively disengaged (threshold >= 20 dB, or ratio <= 1.0) the stage
// bypasses: on the active->bypass edge it clears the engine's envelope buffer once, then keeps
// the threshold/ratio snapshot current so a later re-engage reconfigures. Otherwise it engages
// (setting the active flag), reads the frame's output sample-rate from the context format, and
// re-Configures the embedded CompressorLimiter1 only when a live attribute or the sample-rate
// has drifted from the last-configured snapshot; then it runs the engine over the frame with the
// base channel count. Returns 1.
//
// The snapshot stores after the Configure call RE-READ the attributes from the object (asm
// 0x82B9DA54..0x82B9DA78) rather than reusing the values compared above -- that is load-bearing,
// because Configure clamps mAttribute[ATTRIBUTE_SETATTACKTIME].f32 / mAttribute[ATTRIBUTE_SETRELEASETIME].f32 / mAttribute[ATTRIBUTE_SETTHRESHOLD].f32 in place.
// -------------------------------------------------------------------------------------
BufferStatus Compressor1::Process(PlugIn *pPlugIn, Mixer *ctx, bool /*discontinuity*/)
{
    // The existing layout places the PlugIn view at offset zero.
    Compressor1 *self = reinterpret_cast<Compressor1 *>(pPlugIn);
    const f32 lfThreshold = self->mAttribute[ATTRIBUTE_SETTHRESHOLD].f32;
    f32 lfRatio;

    // The ordered comparisons keep an unordered threshold or ratio bypassed.
    // ARTIST loads the 20 dB threshold at 0x820054CC and unity at 0x82001C98.
    if (lfThreshold < 20.0f && (lfRatio = self->mAttribute[ATTRIBUTE_SETRATIO].f32) > 1.0f)
    {
        if (self->mState == STATE_OFF)
            self->mState = STATE_ON;

        const f32 lfSampleRate = ctx->mpFormat->mfSampleRate;

        // Re-Configure the engine only when a live attribute (or the sample-rate) has drifted
        // from the last-configured snapshot.
        if (lfThreshold != self->mLastThreshold
            || lfRatio != self->mLastRatio
            || self->mAttribute[ATTRIBUTE_SETATTACKTIME].f32 != self->mLastAttackTime
            || self->mAttribute[ATTRIBUTE_SETRELEASETIME].f32 != self->mLastReleaseTime
            || self->mAttribute[ATTRIBUTE_SETCHANNELMODE].f32 != self->mLastChannelMode
            || lfSampleRate != self->mLastSampleRate)
        {
            self->Configure(lfSampleRate);
            self->mLastThreshold   = self->mAttribute[ATTRIBUTE_SETTHRESHOLD].f32;
            self->mLastRatio       = self->mAttribute[ATTRIBUTE_SETRATIO].f32;
            self->mLastAttackTime      = self->mAttribute[ATTRIBUTE_SETATTACKTIME].f32;
            self->mLastReleaseTime     = self->mAttribute[ATTRIBUTE_SETRELEASETIME].f32;
            self->mLastChannelMode = self->mAttribute[ATTRIBUTE_SETCHANNELMODE].f32;
            self->mLastSampleRate  = lfSampleRate;
        }

        CompressorLimiter1::Process(&self->mCompressorLimiter1, ctx,
                                    self->mOutputChannels);
    }
    else
    {
        // Disengaged: clear the engine buffer exactly once on the active->bypass edge.
        if (self->mState == STATE_ON)
        {
            self->mCompressorLimiter1.ClearBuffer();
            self->mState = STATE_OFF;
        }
        self->mLastThreshold = self->mAttribute[ATTRIBUTE_SETTHRESHOLD].f32;
        self->mLastRatio     = self->mAttribute[ATTRIBUTE_SETRATIO].f32;
    }
    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
