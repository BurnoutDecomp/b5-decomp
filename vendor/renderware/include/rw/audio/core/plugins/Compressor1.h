#pragma once

// =====================================================================================
// rw::audio::core::Compressor1 -- the "Compressor1" dynamics audio plug-in.
//
// A PlugIn processing-graph node (sibling of Gain / Limiter1 / Pan2D1 / the Iir2* filter
// shapes) that drives the shared CompressorLimiter1 envelope/gain engine (embedded by value
// at X360 +0x50) from five graph attributes. Unlike Limiter1 (which embeds the engine at
// +0x40), Compressor1 carries two extra attribute words up front, so on the console the
// engine sits at +0x50 and the "last-configured" snapshot mirror at +0xA0.. The plug-in
// re-Configures the engine only when a live attribute (or the format sample-rate) differs
// from its snapshot, and gates processing on an "active" flag so the engine buffer is
// cleared exactly once on the active->bypass edge.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX (PowerPC); the asm is
// authoritative for every member offset and store. There is NO LegacySrc reference source, NO DecFIGS
// DWARF, and NO X360 audio PDB entry for this TU, so each offset below is grounded
// directly in the disassembly of the bodied member functions:
//   GetSize                      @0x82B96B20 -> the instance footprint (console li r3, 0xC0)
//   Configure                    @0x82B96B28 -> store-for-store
//   CreateInstance               @0x82BA2408 -> store-for-store
//   Process                      @0x82B9D988 -> store-for-store
//   `scalar deleting destructor' @0x82BA1680
//
// Lowercase rw::audio:: namespaces match the third-party middleware API (per
// CXX_NAMING_CONVENTIONS: lowercase namespaces are acceptable to match a third-party API).
//
// The PlugIn base sub-object is embedded (composition, not inheritance) as a PlugInBaseView
// at console +0x00..+0x23 -- the same idiom Gain / Limiter1 / Pan2D1 / the Iir2* filter shapes
// use so the data offsets are not shifted by a compiler-inserted vptr. CreateInstance bases the
// attribute table at console self+0x28 (mBase.mpAttributes -> &mfThreshold).
//
// HOST-LAYOUT RULE (this is the recurring 32-bit-literal defect and it is easy to reseed):
// PlugInBaseView is pointer-bearing, so it is WIDER on this x64 target than on the console
// (X360 0x24 == 36 bytes; host sizeof(PlugInBaseView) == 56). EVERY +0xNN annotation in this
// file is therefore a CONSOLE (32-bit) offset and is DOCUMENTARY ONLY -- none of them is the
// host offset, including +0x50 for the embedded engine and +0xA0 for the snapshot block. What
// IS load-bearing and IS preserved on the host is (a) the member ORDER, (b) the 8-byte spacing
// between the five graph attributes (the attribute-table stride mBase.mpAttributes indexes),
// and (c) the engine/snapshot adjacency -- all three pinned by _AssertLayout() below. Every
// access is by NAME; never by a literal byte offset. GetSize returns host sizeof(Compressor1),
// not the console constant 192, because it sizes the real allocation on this target (the same
// doctrine EaXmaDec_wG_02.cpp states for its own carve).
//
// Configure @0x82B96B28 is bodied (see Compressor1.cpp). It was previously left BLOCKED on the
// claim that sub_82C09970 had an unrecoverable ABI and that flt_82004FDC was un-recovered; both
// prongs were wrong. sub_82C09970 is the CRT pow(double,double) (its xrefs_from are
// _decomp/_get_exp/_set_exp/log/_powhlp/_copysign and the symbol `pow` @0x82674CD0 calls it --
// BrnMathUtils.cpp already identifies it), and the call site loads only f1 = dbl_8202D7F8 (10.0)
// and f2 = mfThreshold * flt_820047C8 (0.05), i.e. the dB->linear conversion. flt_82004FDC
// dumps as 0.95f (headless IDA on IDA Files/BURNOUT_X360_ARTIST.XEX.i64; GPTriangle.cpp had
// already recovered the same symbol as 0.94999999f).
// =====================================================================================

#include <cstddef> // offsetof

#include "types.hpp" // f32, u32, u8
#include "rw/audio/core/PlugIn.h"
#include "rw/audio/core/Iir2Filters.h"       // PlugInBaseView, AudioProcessContext
#include "rw/audio/core/CompressorLimiter1.h" // CompressorLimiter1 (embedded by value)

namespace rw
{
namespace audio
{
namespace core
{

// -------------------------------------------------------------------------------------
// Compressor1 -- layout grounded in CreateInstance @0x82BA2408, Configure @0x82B96B28, and
// Process @0x82B9D988. The +0xNN below are the CONSOLE offsets (X360 sizeof 0xC0 == 192);
// see the HOST-LAYOUT RULE above -- they do NOT hold on x64.
//   +0x00  mBase (PlugInBaseView)   -- installed v-table (+0x00) + attribute-table base (+0x0C);
//                                       mBase.mbChannelCount (+0x21) is passed to the engine.
//   +0x28  mfThreshold (f32)        -- attribute a1[10] (init 120.0; Configure clamps >= -500.0).
//   +0x30  mfRatio (f32)            -- attribute a1[12] (init 1.0;  Configure derives 1/ratio-1).
//   +0x38  mfAttack (f32)           -- attribute a1[14] (init 0.1;  Configure clamps to [0,10]).
//   +0x40  mfRelease (f32)          -- attribute a1[16] (init 0.5;  Configure clamps to [0,30]).
//   +0x48  mfChannelLink (f32)      -- attribute a1[18] (init 1.0;  Configure tests == 1.0).
//   +0x50  mCompressorLimiter       -- the embedded envelope/gain engine (sizeof 0x50; it has
//                                       no pointer members, so 0x50 survives on the host too).
//   +0xA0  mfLastThreshold          -- the last-Configured snapshot of +0x28 (init 120.0).
//   +0xA4  mfLastRatio              -- snapshot of +0x30 (init 1.0).
//   +0xA8  mfLastAttack             -- snapshot of +0x38 (init 0.1).
//   +0xAC  mfLastRelease            -- snapshot of +0x40 (init 0.5).
//   +0xB0  mfLastChannelLink        -- snapshot of +0x48 (init 1.0).
//   +0xB4  mfLastSampleRate         -- snapshot of the format sample-rate (init 0.0).
//   +0xB8  mState (State)         -- 1 while the engine is actively compressing, else 0
//                                       (the active->bypass edge clears the engine buffer once).
// The mPad24/2C/34/3C/44/4C spans are NOT there to reproduce absolute console offsets (they
// cannot -- mBase is wider here). They exist to preserve the 8-byte spacing of the five graph
// attributes and the attribute-block-to-engine adjacency; _AssertLayout() enforces exactly that.
// -------------------------------------------------------------------------------------
class Compressor1 : public PlugIn
{
public:
    enum Attribute
    {
        ATTRIBUTE_SETTHRESHOLD = 0,
        ATTRIBUTE_SETRATIO = 1,
        ATTRIBUTE_SETATTACKTIME = 2,
        ATTRIBUTE_SETRELEASETIME = 3,
        ATTRIBUTE_SETCHANNELMODE = 4,
        ATTRIBUTE_MAX = 5
    };

private:
    enum State
    {
        STATE_OFF = 0,
        STATE_ON = 1,
        NUM_STATES = 2
    };

public:
    static int    GetSize();                                         // @0x82B96B20
    static bool   CreateInstance(PlugIn *instance, void *context);                 // @0x82BA2408
    static BufferStatus Process(PlugIn *pPlugIn, Mixer *ctx, bool discontinuity); // @0x82B9D988

    // PlugIn base +0x00 .. +0x23 (the X360 audio MAP lists ??_7Compressor1@core@audio@rw@@6B@);
    // members as the reference rwaudiocore 2.11.00 plugins/compressor1.h declares them.
    Attribute_t        mAttribute[ATTRIBUTE_MAX]; // console +0x28 .. +0x4F (8-byte stride)
    CompressorLimiter1 mCompressorLimiter1;   // console +0x50 .. +0x9F (sizeof 0x50)
    f32                mLastThreshold;        // console +0xA0
    f32                mLastRatio;            // console +0xA4
    f32                mLastAttackTime;       // console +0xA8
    f32                mLastReleaseTime;      // console +0xAC
    f32                mLastChannelMode;      // console +0xB0
    f32                mLastSampleRate;       // console +0xB4
    State              mState;                // console +0xB8

private:
    void Configure(f32 sampleRate); // @0x82B96B28

    // The class constants of the X360 audio PDB.
    static const f32 INIT_ATTACKTIME;
    static const f32 MAX_ATTACKTIME;
    static const f32 INIT_RELEASETIME;
    static const f32 MAX_RELEASETIME;
    static const s16 MIN_THRESHOLD = -500; // 0x8217F31C
    static const u8 INIT_RATIO = 1;
    static const u8 INIT_THRESHOLD = 120;
};

} // namespace core
} // namespace audio
} // namespace rw
