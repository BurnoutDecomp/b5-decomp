#pragma once

// =====================================================================================
// rw::audio::core::Pan2D -- the surround "Pan2D" spatial panner plug-in.
//
// A PlugIn processing-graph node (sibling of Gain / Send / Rechannel / Resample and the
// Iir2* filter shapes) that pans a mono input around a 2..6-speaker output ring from an
// azimuth angle plus a "radius" (point-source-vs-omnidirectional) blend, de-clicking level
// changes with a 64-sample gain ramp via rw::audio::core::CopyWithGainRamp. Distinct from
// the simpler Pan2D1 stereo panner in this same directory.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX (PowerPC); the asm is
// authoritative for member offsets. The Xbox 360 audio PDB and MAP corroborate the
// layout and the private speaker setup methods:
//   GetSize                 @0x82B982C0 -> 240 (0xF0)
//   GetPlugInDescRunTime    @0x82B984E8 -> the registered "Pan2D" descriptor
//   ComputeTransform        @0x82B984F8
//   SpeakerConfig           @0x82B985D0
//   ComputeZeroRadiusLevels @0x82B99930
//   ComputeLevels           @0x82B999B0
//   RampPanOutput           @0x82B99D18
//   Process                 @0x82B99ED8
//   CreateInstance          @0x82BA34A0
//   `vector deleting destructor' @0x82BA1AB8
//
// Lowercase rw::audio:: namespaces match the third-party middleware API. The PlugIn base
// sub-object is embedded (composition, not inheritance) as a PlugInBaseView so the data
// offsets are not shifted by a compiler-inserted vptr -- the same idiom Gain / the Iir2*
// filter shapes / Resample use (see Iir2Filters.h). +0x00 is the installed v-table word,
// mBase.mpAttributes (+0x0C) is pointed at the first input attribute (mfAzimuth @+0x28) so
// the base SetAttribute writes land there, and the active output channel count (the panner's
// per-channel bound) lives in mBase.mbChannelCount (+0x21).
// =====================================================================================

#include "types.hpp" // f32, u8, u16, s32
#include "rw/audio/core/PlugIn.h"
#include "rw/audio/core/Iir2Filters.h" // PlugInBaseView / AudioProcessContext / AudioChannelBuffer

namespace rw
{
namespace audio
{
namespace core
{

// -------------------------------------------------------------------------------------
// Pan2D -- byte-exact layout (sizeof 0xF0 == 240, GetSize @0x82B982C0).
//
// Input attributes (+0x28..+0x4C) are an 8-byte-stride attribute table (the base
// mpAttributes points at &mfAzimuth); the cached "last applied" snapshot (+0x50..+0x60)
// is a tightly packed f32[5] compared each Process to decide the fast (levels unchanged)
// vs. slow (recompute + ramp) path. The speaker geometry (+0x64..+0x78), the four 2x2
// per-sector rotation matrices (+0x7C..+0xBB, written by ComputeTransform), the
// omnidirectional "zero radius" per-channel levels (+0xBC.., written by
// ComputeZeroRadiusLevels) and the final per-output-channel levels (+0xD4.., written by
// ComputeLevels) complete the record.
// -------------------------------------------------------------------------------------
class Pan2D : public PlugIn
{
public:
    // The X360 audio PDB's constructor parameters and default-angle setters.
    struct ConstructorParams
    {
        f32 frontAngle;
        f32 rearAngle;
    };

    enum Attribute
    {
        ATTRIBUTE_SETAZIMUTH = 0,
        ATTRIBUTE_SETRADIUS = 1,
        ATTRIBUTE_SETCENTERLEVEL = 2,
        ATTRIBUTE_SETMAINLEVEL = 3,
        ATTRIBUTE_SETLFELEVEL = 4,
        ATTRIBUTE_MAX = 5
    };

    static int    GetSize();                                                 // @0x82B982C0 -> 240
    static PlugInDescRunTime *GetPlugInDescRunTime();                                    // @0x82B984E8
    static bool CreateInstance(PlugIn* instance, void* context);           // @0x82BA34A0
    void ComputeLevels();                               // @0x82B999B0
    void RampPanOutput(SampleBuffer *pDstSampleBuffer, SampleBuffer *pSrcSampleBuffer,
                       f32 *oldLevels);                                    // @0x82B99D18
    static BufferStatus Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity); // @0x82B99ED8

    // PlugIn base +0x00 .. +0x23 (the X360 audio MAP lists ??_7Pan2D@core@audio@rw@@6B@); the five
    // attributes as the reference rwaudiocore 2.11.00 plugins/pan2d.h declares them.
    Attribute_t mAttribute[ATTRIBUTE_MAX];     // +0x28 .. +0x4F (8-byte stride)
    // ---- cached last-applied input snapshot (packed f32[5]) ----
    f32        mPreviousAzimuth;              // +0x50 -- last azimuth (radians)
    f32        mPreviousRadius;                  // +0x54
    f32        mPreviousCenterLevel;                  // +0x58
    f32        mPreviousMainLevel;                    // +0x5C
    f32        mPreviousLfeLevel;                 // +0x60
    // ---- speaker geometry ----
    f32        mConstructorFrontAngle;              // +0x64 -- configured front half-angle (degrees)
    f32        mConstructorRearAngle;               // +0x68 -- configured rear half-angle (degrees)
    f32        mFrontAngle;               // +0x6C -- front half-angle (radians)
    f32        mRearAngle;              // +0x70 -- rear half-angle (radians)
    f32        mFrontProjection;                 // +0x74 -- 2*cos(mFrontAngle)
    f32        mRearProjection;                  // +0x78 -- 2*cos(PI - mRearAngle)
    // ---- four 2x2 per-sector rotation matrices (ComputeTransform) ----
    f32        mfSectorMatrix[4][4];         // +0x7C .. +0xBB
    // The audio PDB declares six levels at +0xBC. ARTIST 0x82B99930 sets the five spatial levels.
    f32        mR0Level[6];         // +0xBC .. +0xD3
    // ---- final per-output-channel levels (ComputeLevels; [0..4] spatial, [5] LFE) ----
    f32        mLevel[6];                    // +0xD4 .. +0xEB
    u8         mConstructorPresent;                   // +0xEC -- an explicit speaker config was supplied

private:
    void SpeakerConfig();                                // @0x82B985D0
    void ComputeTransform(int sector, f32 angleA, f32 angleB); // @0x82B984F8
    void ComputeZeroRadiusLevels();                       // @0x82B99930
};

// NB: the +0xNN annotations above are the X360 (32-bit-pointer) offsets from the ARTIST asm
// and are documentary only -- on the x64 PC compile the PlugInBaseView pointer members widen,
// so only member ORDER is load-bearing and every access is by name (the same idiom Gain.h /
// Iir2Filters.h use). GetSize returns the X360 constant 240, not sizeof(Pan2D).

} // namespace core
} // namespace audio
} // namespace rw
