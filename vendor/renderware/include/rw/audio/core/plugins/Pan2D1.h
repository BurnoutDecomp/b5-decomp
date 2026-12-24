#pragma once

// =====================================================================================
// rw::audio::core::Pan2D1 -- the "Pan2D1" spatial (2D) panner plug-in.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every member offset and every store. The DecFIGS DWARF for this type
// carries only the plug-in registration GUID (pan2d1.h:48, DecoderDesc::Guid =
// 1349399089); there is NO struct layout, NO LegacySrc reference source, and NO X360 audio
// PDB entry for it, so every offset below is grounded directly in the disassembly
// of the bodied member functions:
//   GetPlugInDescRunTime          @0x82B98748 -> the registered "Pan2D1" descriptor
//   GetSize                       @0x82B982C8 -> 440 (0x1B8)
//   SpeakerConfig                 @0x82B98758 -> build the speaker-direction / inverse-pan matrix
//   EmitterConfig                 @0x82B98900 -> map emitter azimuth/spread to per-source pan targets
//   ComputePerimeterTerm          @0x82B98F78 -> per-source perimeter (edge-sector) gain accumulation
//   ComputeLevels                 @0x82B991D8 -> normalise per-source gain vectors
//   PanOutput                     @0x82B995C8 -> apply the pan matrix to the frame (hard set)
//   RampPanOutput                 @0x82B99340 -> apply with a de-clicked gain ramp
//   Process                       @0x82B997C8 -> per-frame entry (recompute-if-changed + ping-pong)
//   `scalar deleting destructor'  @0x82BA1B00 -> reinstall base vtable, conditional free
//
// (ComputeInteriorTerm @0x82B98xxx lives in a sibling TU; it is declared here and called by
//  ComputeLevels, but its body is reconstructed elsewhere.)
//
// Sibling to the committed rw::audio::core plug-in homes (Gain, Limiter1, the Iir2* filter
// shapes, ...). Like them the PlugIn base sub-object is EMBEDDED by value (composition, not
// inheritance) as a PlugInBaseView at +0x00 so the compiler inserts no second vptr and the
// data offsets are not shifted. The +0xNN annotations are the X360 (32-bit) offsets and are
// documentary only -- on the x64 PC target the PlugInBaseView pointer members widen, so only
// the member ORDER is load-bearing and every access below is by name / by array index.
// GetSize returns the X360 constant 440, not sizeof(Pan2D1).
//
// Lowercase rw::audio:: namespaces match the third-party middleware API (per
// CXX_NAMING_CONVENTIONS: lowercase namespaces are acceptable to match a third-party API).
// =====================================================================================

#include "types.hpp"                     // f32, f64, s32, u32
#include "rw/audio/core/PlugIn.h"
#include "rw/audio/core/Mixer.h"

namespace rw
{
namespace audio
{
namespace core
{

// Names, layout and signatures: X360 audio PDB (Pan2D1, 0x1B8 bytes; Emitter, Speaker).
class Pan2D1 : public PlugIn
{
public:
    enum NormalizationMode
    {
        NORMALIZATIONMODE_UNIT,
        NORMALIZATIONMODE_NUM_INPUT_CHANNELS,
        NORMALIZATIONMODE_SQRT_NUM_INPUT_CHANNELS,
        NORMALIZATIONMODE_MAX
    };

    struct ConstructorParams
    {
        f32 frontAngle;        // +0x00 -- degrees
        f32 rearAngle;         // +0x04 -- degrees
        f32 normalizationMode; // +0x08 -- NormalizationMode, as a float
    };

    enum Attribute
    {
        ATTRIBUTE_SETPANANGLE,
        ATTRIBUTE_SETPANDISTANCE,
        ATTRIBUTE_SETPANSIZE,
        ATTRIBUTE_SETPANTWIST,
        ATTRIBUTE_SETCENTERLEVEL,
        ATTRIBUTE_SETMAINLEVEL,
        ATTRIBUTE_SETLFELEVEL,
        ATTRIBUTE_MAX
    };

    enum { KU_GUID = 1349399089u };

    static char **GetPlugInDescRunTime();                                  // @0x82B98748
    static int GetSize();                                                  // @0x82B982C8 -> 440
    static bool CreateInstance(PlugIn *pPlugIn, void *pConstructorParams);          // @0x82BA3540
    static BufferStatus Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity); // @0x82B997C8

private:
    // Channel order of the five panned speakers.
    enum
    {
        FRONTLEFT,
        CENTER,
        FRONTRIGHT,
        REARLEFT,
        REARRIGHT,
        MAX_PANNED
    };

    struct Emitter
    {
        void Set(f32 newX, f32 newY);
        void ComputeAngle();

        f32 x;
        f32 y;
        f32 dist; // squared distance, held at 1.0
        f32 angle;
    };

    struct Speaker
    {
        void Set(f32 angle);                                               // @0x82B986F0

        f32 x;
        f32 y;
    };

    void ComputeTransform(f32 (*xform)[2], Speaker &startSpeaker, Speaker &endSpeaker);
    void SpeakerConfig();                                                  // @0x82B98758
    void EmitterConfig();                                                  // @0x82B98900
    void ComputeInteriorTerm(int emitter);                                 // @0x82B98DB8
    void ComputePerimeterTerm(int emitter);                                // @0x82B98F78
    void ComputeLevels();                                                  // @0x82B991D8
    void RampPanOutput(SampleBuffer *pDstSampleBuffer, SampleBuffer *pSrcSampleBuffer,
                       f32 (*oldLevels)[MAX_PANNED], f32 oldLFELevel);     // @0x82B99340
    void PanOutput(SampleBuffer *pDstSampleBuffer, SampleBuffer *pSrcSampleBuffer); // @0x82B995C8

    static f32 mDefaultConstructorFrontAngle;
    static f32 mDefaultConstructorRearAngle;
    static f32 mDefaultConstructorNormMode;

    Attribute_t mAttribute[ATTRIBUTE_MAX]; // +0x28
    f32 mPreviousPanAngle;                 // +0x60
    f32 mPreviousPanDistance;              // +0x64
    f32 mPreviousPanSize;                  // +0x68
    f32 mPreviousPanTwist;                 // +0x6C
    f32 mPreviousCenterLevel;              // +0x70
    f32 mPreviousMainLevel;                // +0x74
    f32 mPreviousLfeLevel;                 // +0x78
    f32 mConstructorFrontAngle;            // +0x7C
    f32 mConstructorRearAngle;             // +0x80
    f32 mNormalizationFactor;              // +0x84
    f32 mFrontProjection;                  // +0x88
    f32 mFrontXForm[2][2];                 // +0x8C
    f32 mRightXForm[2][2];                 // +0x9C
    f32 mRearXForm[2][2];                  // +0xAC
    f32 mLeftXForm[2][2];                  // +0xBC
    int mNumEmitters;                      // +0xCC
    int mNumSpeakers;                      // +0xD0
    f32 mLevel[MAX_PANNED][MAX_PANNED];    // +0xD4
    f32 mLFELevel;                         // +0x138
    Speaker mSpeakers[MAX_PANNED];         // +0x13C
    Emitter mEmitters[MAX_PANNED];         // +0x164
};

} // namespace core
} // namespace audio
} // namespace rw
