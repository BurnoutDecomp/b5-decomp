// =====================================================================================
// rw::audio::core::Limiter1 bodies -- the "Limiter1" dynamics audio plug-in.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store/branch. The vendor limiter1.h (references/LegacySrc/.../
// rwaudiocore/2.11.00/include/rw/audio/core/plugins/limiter1.h) supplies the authoritative
// NAMES and matches the ARTIST layout member-for-member. See plugins/Limiter1.h.
//   GetPlugInDescRunTime         @0x82B97AA0 -- returns the registered "Limiter1" descriptor
//   GetSize                      @0x82B97DA8 -- console 168 (0xA8); host sizeof (stage carve)
//   `scalar deleting destructor' @0x82BA18C0 -- reinstalls base vtable, conditional free
//   CreateInstance               @0x82BA2F28 -- store-for-store
//   Configure                    @0x82B97AB0 -- store-for-store (UNBLOCKED, phase E)
//   Process                      @0x82B9E3A0 -- branch-for-branch (phase E callback wave)
//
// Configure's two former blockers are RESOLVED (decode report
// progress/scratch_dossiers/limiter1_configure_decode_codex.md, adversarially verified):
//   * sub_82C09970 IS the X360 CRT double-precision pow(x, y) core (x in f1, y in f2,
//     double result in f1) -- identified by its log2(e)/ln(2) polynomial constant block,
//     its negative-base integral-exponent classification, its _decomp/_get_exp/_set_exp
//     call tree, and the named `pow` wrapper @0x82674CD0 that frsp's its result. All 46
//     exported call sites across 25 dossiers agree on that register contract (including
//     Butterworth::CalculateFilterCoefficients @0x82B64698, whose own flagged block on
//     this helper is likewise resolved).
//   * the two rodata constants are flt_82004FDC == 0.95f and flt_8200D5A4 == -0.9f (see
//     the constant block below).
// =====================================================================================

#include "rw/audio/core/plugins/Limiter1.h"
#include "rw/audio/core/PlugIn.h"   // PlugInDescRunTime (the real descriptor record)
#include "rw/audio/core/Mixer.h"    // the process context (mpFormat -> mfSampleRate)

#include <cmath>
#include <cstddef> // offsetof

namespace rw
{
namespace audio
{
namespace core
{

const f32 Limiter1::LIMITER_RATIO = 10.0f;
const f32 Limiter1::ATTACKTIME = 0.05f;         // 0x820047C8
const f32 Limiter1::INIT_RELEASETIME = 0.1f;    // 0x8215BF00
const f32 Limiter1::MAX_RELEASETIME = 10.0f;    // 0x8215BF14

namespace
{
    // Rounds half away from zero. The audio PDB's line table gives each rounding in Configure one source line
    // (limiter1process.cpp 111 and 112), so it is an inline function; no build gives its name.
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

// The dispatch thunk for the record's Process slot: the console callback's r3 is the
// instance and the PC body is already the (instance, ctx, flag) static, so the descriptor
// stores Process directly -- no thunk needed here (contrast the member-bodied filters).

// off_82F8D150 -- the "Limiter1" runtime descriptor, REAL (descriptor-record wave; record
// dump progress/scratch_dossiers/plugindesc_layout_codex.md). Metadata FLAG'd null per the
// descriptor-wave convention (no committed consumer reads them).
static PlugInDescRunTime g_Limiter1Desc = {
    "Limiter1",
    reinterpret_cast<void *>(&Limiter1::GetSize),         // @0x82B97DA8
    &Limiter1::CreateInstance,  // @0x82BA2F28
    0,
    reinterpret_cast<void *>(&Limiter1::Process),         // @0x82B9E3A0
    0, 0, 0, 0,
    0,
    0x4C693130u,       // 'Li10'
    4, 0, 3, 0, 0, 0,
    0
};

// -------------------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B97AA0 -- return the address of the registered descriptor record
// (its label is the string "Limiter1").
//   return &off_82F8D150;
// -------------------------------------------------------------------------------------
char **Limiter1::GetPlugInDescRunTime()
{
    return reinterpret_cast<char **>(&g_Limiter1Desc); // &off_82F8D150
}

// -------------------------------------------------------------------------------------
// GetSize @0x82B97DA8 -- the plug-in instance footprint.
//   li r3, 0xA8
// -------------------------------------------------------------------------------------
int Limiter1::GetSize()
{
    // X360-LITERAL TRAP (the stage-carve audit, phase-D follow-up): the console
    // immediate under-allocates the widened host object -- GetSize is the stage
    // factory's allocation stride, so return host sizeof (the RawPuller2/Send/
    // SinePlayer precedent).
    return static_cast<int>(sizeof(Limiter1));   // X360: li r3, 0xA8 (168)
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82BA2F28 -- placement-init a Limiter1 over `self`.
//
// First PlugIn::Initialize<Limiter1>(self, 0x28), the out-of-line template instance the
// console calls. Its whole body: when self is non-null, install the Limiter1 v-table and
// construct the embedded CompressorLimiter1, whose construction is the XMemSet of its
// 48-byte per-channel history at +0x40 (the same clear CompressorLimiter1::ClearBuffer
// performs); then, when the attribute offset is non-zero, base mpAttributes at
// self + offset. It writes nothing else: the base mpSystem / mpVoice words are the
// factory's, set before CreateInstance runs.
//
// Then the limiter latches its three graph-attribute defaults (120.0 / 0.1 / 1.0), mirrors
// them into the change-detect block at +0x90, and clears +0x9C / +0xA0. The store order
// below matches the asm. Returns 1.
// -------------------------------------------------------------------------------------
bool Limiter1::CreateInstance(PlugIn* instance, void* /*context*/)
{
    Limiter1* self = static_cast<Limiter1*>(instance);
    // Reference plugin.h:1776; ARTIST calls the out-of-line instance (li r4,0x28; bl 0x82BA1418).
    Initialize(self, offsetof(Limiter1, mAttribute));

    self->mAttribute[ATTRIBUTE_SETTHRESHOLD].f32 = INIT_THRESHOLD;
    self->mAttribute[ATTRIBUTE_SETRELEASETIME].f32 = INIT_RELEASETIME;
    self->mAttribute[ATTRIBUTE_SETCHANNELMODE].f32 = 1.0f;
    self->mLastThreshold = INIT_THRESHOLD;
    self->mLastReleaseTime = INIT_RELEASETIME;
    self->mLastChannelMode = 1.0f;
    self->mLastSampleRate = 0.0f;
    self->mState = STATE_OFF;
    return true;
}

// -------------------------------------------------------------------------------------
// Configure @0x82B97AB0 -- map the three graph attributes onto the embedded
// CompressorLimiter1's coefficient block. r3=self, f1=sampleRate (the ONLY incoming
// arguments; the former 8-arg spelling was a Hex-Rays artifact).
//
// Ordered clamp of the release attribute, dB -> linear threshold through pow(10, dB/20),
// the 0.95 hysteresis for the off threshold, a FIXED 50 ms attack, the attribute-driven
// release, and the grouped/independent channel flag.
// -------------------------------------------------------------------------------------
void Limiter1::Configure(f32 sampleRate)
{
    if (mAttribute[ATTRIBUTE_SETRELEASETIME].f32 < 0.0f)
        mAttribute[ATTRIBUTE_SETRELEASETIME].f32 = 0.0f;
    else if (mAttribute[ATTRIBUTE_SETRELEASETIME].f32 > MAX_RELEASETIME)
        mAttribute[ATTRIBUTE_SETRELEASETIME].f32 = MAX_RELEASETIME;

    const f32 thresholdOn = static_cast<f32>(pow(10.0, static_cast<f64>(mAttribute[ATTRIBUTE_SETTHRESHOLD].f32 * 0.05f)));
    const f32 thresholdOff = thresholdOn * 0.95f;
    const f32 compExponent = 1.0f / LIMITER_RATIO - 1.0f;

    const s32 attackSamples = RoundHalfAwayFromZero(sampleRate * ATTACKTIME);
    s32 releaseSamples = RoundHalfAwayFromZero(sampleRate * mAttribute[ATTRIBUTE_SETRELEASETIME].f32);
    if (releaseSamples == 0)
        releaseSamples = 1;

    bool groupChannels;
    if (mAttribute[ATTRIBUTE_SETCHANNELMODE].f32 == CHANNELMODE_GROUPED)
        groupChannels = true;
    else
        groupChannels = false;

    mCompressorLimiter1.Configure(thresholdOn, thresholdOff, compExponent, attackSamples, releaseSamples,
                                  groupChannels);
}

// -------------------------------------------------------------------------------------
// Process @0x82B9E3A0 -- the registered Process callback. r5 (discontinuity) is NEVER read;
// every path returns BUFFERSTATUS_AVAILABLE (1).
//
// Above the MAX_THRESHOLD dB boundary the limiter is inaudible, so it switches itself OFF
// (clearing the envelope history once, on the ON->OFF edge) and processes NOTHING. Below it,
// it switches ON and reconfigures only when one of {threshold, release, channel mode, the
// context's sample rate} differs from its cache.
// -------------------------------------------------------------------------------------
BufferStatus Limiter1::Process(PlugIn *pPlugIn, Mixer *ctx, bool /*discontinuity*/)
{
    // The existing layout places the PlugIn view at offset zero.
    Limiter1 *self = reinterpret_cast<Limiter1 *>(pPlugIn);
    const f32 lfThreshold = self->mAttribute[ATTRIBUTE_SETTHRESHOLD].f32; // lfs +0x28

    // NaN stays bypassed. ARTIST loads the 20 dB threshold from 0x820054CC.
    if (!(lfThreshold < 20.0f))
    {
        if (self->mState == STATE_ON)
        {
            self->mCompressorLimiter1.ClearBuffer();
            self->mState = STATE_OFF;
        }
        // Only the THRESHOLD cache is refreshed on this path -- the release/mode/rate
        // caches stay stale, so a later reactivation skips Configure only if those still
        // match as well (asm-exact; not an oversight to "fix").
        self->mLastThreshold = self->mAttribute[ATTRIBUTE_SETTHRESHOLD].f32; // stfs +0x90
    }
    else
    {
        if (self->mState == STATE_OFF)
            self->mState = STATE_ON;   // a nonzero (already-on) state is left unchanged

        const f32 lfSampleRate = ctx->mpFormat->mfSampleRate; // lfs 0xC(ctx->+0x30018)

        // Reconfigure when ANY of the four cached inputs differs. Each compare is fcmpu + bne,
        // so an unordered (NaN) live value counts as "changed".
        if (lfThreshold != self->mLastThreshold ||
            self->mAttribute[ATTRIBUTE_SETRELEASETIME].f32 != self->mLastReleaseTime ||
            self->mAttribute[ATTRIBUTE_SETCHANNELMODE].f32 != self->mLastChannelMode ||
            lfSampleRate != self->mLastSampleRate)
        {
            self->Configure(lfSampleRate);

            // The caches are refreshed ONLY after Configure, and they re-read the live values
            // (Configure may have clamped the release time in place).
            self->mLastThreshold   = self->mAttribute[ATTRIBUTE_SETTHRESHOLD].f32;   // +0x90
            self->mLastReleaseTime = self->mAttribute[ATTRIBUTE_SETRELEASETIME].f32; // +0x94
            self->mLastChannelMode = self->mAttribute[ATTRIBUTE_SETCHANNELMODE].f32; // +0x98
            self->mLastSampleRate  = lfSampleRate;                                        // +0x9C
        }

        // The kernel reads the source, writes the destination, and performs the src/dst SWAP
        // ITSELF -- which is exactly why this body does not swap (the two must stay distinct
        // while the gain curve is being built in the destination).
        CompressorLimiter1::Process(&self->mCompressorLimiter1, ctx,
                                    self->mOutputChannels); // lbz +0x21
    }
    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
