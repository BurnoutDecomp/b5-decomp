// =====================================================================================
// rw::audio::core::Pan2D bodies -- the surround spatial panner plug-in.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store/branch. The Xbox 360 audio PDB and MAP corroborate the
// private speaker setup declarations. See Pan2D.h for the layout and
// the per-function ARTIST addresses. Every body is a branch-for-branch / store-for-store
// equivalent of the disassembly; the compiler register-save/restore thunks
// (_savefpr_2x / _savegprlr_2x / _restfpr_2x / _restgprlr_2x) are pure prologue/epilogue
// and are dropped, and the `blkmov` intrinsic is the compiler's inlined memcpy.
// =====================================================================================

#include "rw/audio/core/plugins/Pan2D.h"
#include "rw/audio/core/PlugIn.h"  // PlugInDescRunTime (the real descriptor record)
#include "rw/audio/core/MixKernels.h" // CopyWithGain, CopyWithGainRamp

#include <cmath>   // sin, cos, floor, sqrtf
#include <cstddef> // offsetof
#include <cstring> // memcpy (the X360 `blkmov` intrinsic)

namespace rw
{
namespace audio
{
namespace core
{

// off_8217F4A4 -- the Pan2D v-table installed at construction. off_820AA810 -- the base
// PlugIn v-table the deleting destructor reinstalls before any free. off_82F8EFB8 -- the
// registered run-time descriptor record (its +0x00 label is the string "Pan2D"). These are
// opaque data symbols in the XEX (no exported contents); modelled as honest placeholder
// storage so the bodies below link without fabricating their contents (same idiom as Gain).
// off_82F8EFB8 -- the "Pan2D" runtime descriptor, REAL (descriptor-record wave).
// Metadata FLAG'd null.
static PlugInDescRunTime g_Pan2DDesc = {
    "Pan2D",
    reinterpret_cast<void *>(&Pan2D::GetSize),        // @0x82B982C0
    &Pan2D::CreateInstance, // @0x82BA34A0
    0,
    reinterpret_cast<void *>(&Pan2D::Process),        // @0x82B99ED8
    0, 0, 0, 0,
    0,
    0x506E3230u,       // 'Pn20'
    4, 2, 5, 0, 0, 0,
    0
};

// The default speaker angles in degrees (0x82F8EEC8 / 0x82F8EECC, the PDB's names).
static f32 gFrontAngle = 45.0f;
static f32 gRearAngle = 135.0f;


// -------------------------------------------------------------------------------------
// GetSize @0x82B982C0 -- the plug-in's instance size in bytes.
// -------------------------------------------------------------------------------------
int Pan2D::GetSize()
{
    // X360-LITERAL TRAP (the stage-carve audit, phase-D follow-up): the console
    // immediate under-allocates the widened host object -- GetSize is the stage
    // factory's allocation stride, so return host sizeof (the RawPuller2/Send/
    // SinePlayer precedent).
    return static_cast<int>(sizeof(Pan2D));   // X360: li r3, 0xF0 (240)
}

// -------------------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B984E8 -- return the address of the registered descriptor
// record (its label is the string "Pan2D").
// -------------------------------------------------------------------------------------
PlugInDescRunTime *Pan2D::GetPlugInDescRunTime()
{
    return &g_Pan2DDesc; // &off_82F8EFB8 (the record address)
}

// -------------------------------------------------------------------------------------
// ComputeTransform @0x82B984F8 -- build the 2x2 rotation matrix for output sector `sector`
// from the two boundary angles (angleA, angleB), and store it into mfSectorMatrix[sector].
//   det = 1 / (cos(angleB)*sin(angleA) - sin(angleB)*cos(angleA))
//   m[0] =  det*cos(angleB);  m[1] = -det*sin(angleB)
//   m[2] = -det*cos(angleA);  m[3] =  det*sin(angleA)
// The XDK float sin/cos overloads call the double CRT routines and round the results
// to single precision, as at 0x82B98528..0x82B98560.
// -------------------------------------------------------------------------------------
void Pan2D::ComputeTransform(int sector, f32 angleA, f32 angleB)
{
    const f32 sinA = std::sin(angleA);
    const f32 cosA = std::cos(angleA);
    const f32 sinB = std::sin(angleB);
    const f32 cosB = std::cos(angleB);

    const f32 det = 1.0f / ((cosB * sinA) - (sinB * cosA));

    mfSectorMatrix[sector][0] =  det * cosB; // +0x7C
    mfSectorMatrix[sector][1] = -(det * sinB); // +0x80
    mfSectorMatrix[sector][2] = -(det * cosA); // +0x84
    mfSectorMatrix[sector][3] =  det * sinA; // +0x88
}

// -------------------------------------------------------------------------------------
// SpeakerConfig @0x82B985D0 -- derive the speaker geometry from the (configured or default)
// front/rear half-angles, then build the four per-sector rotation matrices.
// -------------------------------------------------------------------------------------
void Pan2D::SpeakerConfig()
{
    if (mConstructorPresent)
    {
        mFrontAngle = mConstructorFrontAngle * 0.017453292f;
        mRearAngle = mConstructorRearAngle * 0.017453292f;
    }
    else
    {
        mFrontAngle = gFrontAngle * 0.017453292f;
        mRearAngle = gRearAngle * 0.017453292f;
    }

    mFrontProjection = 2.0f * std::cos(mFrontAngle);
    mRearProjection = 2.0f * std::cos(3.1415927f - mRearAngle); // 0x8215A980

    ComputeTransform(0, -mFrontAngle, mFrontAngle);
    ComputeTransform(1, mFrontAngle, mRearAngle);
    ComputeTransform(2, mRearAngle, -mRearAngle);
    ComputeTransform(3, -mRearAngle, -mFrontAngle);
}

// -------------------------------------------------------------------------------------
// ComputeZeroRadiusLevels @0x82B99930 -- the omnidirectional (radius == 0) per-channel
// level set: front L/R share one gain, rear L/R share one gain, and (6-ch only) the centre
// carries the spread level; all normalised to unit power.
// -------------------------------------------------------------------------------------
void Pan2D::ComputeZeroRadiusLevels()
{
    f32 centre = 0.0f;
    if (GetOutputChannels() == 6)
        centre = mAttribute[ATTRIBUTE_SETCENTERLEVEL].f32; // +0x38

    const f32 front = (1.0f - centre) / mFrontProjection;     // +0x74
    const f32 rear  = 1.0f / mRearProjection;                 // +0x78

    const f32 pairPower = ((front * front) * 2.0f) + ((rear * rear) * 2.0f);
    const f32 norm = 1.0f / sqrtf(pairPower + (centre * centre));

    mR0Level[0] = mR0Level[1] = norm * front;
    mR0Level[2] = mR0Level[3] = norm * rear;
    mR0Level[4] = norm * centre;
}

// -------------------------------------------------------------------------------------
// ComputeLevels @0x82B999B0 -- compute the per-output-channel levels for the current
// azimuth/radius. Stereo (2-ch) uses a constant-power sin/cos law; surround crossfades the
// omnidirectional zero-radius levels (scaled by sqrt(1-radius^2)) with a directional
// contribution steered through the per-sector rotation matrices (scaled by radius), then
// renormalises to constant power * master gain.
// -------------------------------------------------------------------------------------
void Pan2D::ComputeLevels()
{
    const u32 numOutputChannels = GetOutputChannels();
    const f32 azimuth = mAttribute[ATTRIBUTE_SETAZIMUTH].f32 * 0.017453292f;
    const f32 radius = mAttribute[ATTRIBUTE_SETRADIUS].f32;
    const f32 centerLevel = mAttribute[ATTRIBUTE_SETCENTERLEVEL].f32;
    const f32 mainLevel = mAttribute[ATTRIBUTE_SETMAINLEVEL].f32;
    const f32 lfeLevel = mAttribute[ATTRIBUTE_SETLFELEVEL].f32;

    if (numOutputChannels == 2)
    {
        // Constant-power stereo.
        const f32 right = (std::sin(azimuth) + 1.0f) * 0.5f;
        mLevel[0] = sqrtf(1.0f - right) * mainLevel;
        mLevel[1] = sqrtf(right) * mainLevel;
        return;
    }

    mLevel[5] = lfeLevel;

    // The part of the signal without direction.
    const f32 r0Scale = sqrtf(1.0f - radius * radius);
    mLevel[0] = mR0Level[0] * r0Scale;
    mLevel[1] = mR0Level[1] * r0Scale;
    mLevel[2] = mR0Level[2] * r0Scale;
    mLevel[3] = mR0Level[3] * r0Scale;
    mLevel[4] = mR0Level[4] * r0Scale;

    // Bring the angle into [-front, 2 pi - front), then add the directional part between the two
    // speakers around it.
    const f32 turns = (azimuth + mFrontAngle) * 0.15915494f; // 0x82001C90
    const f32 angle = (turns - static_cast<f32>(floor(turns))) * 6.2831855f - mFrontAngle; // 0x82001C94
    const f32 sine = std::sin(angle);
    const f32 cosine = std::cos(angle);

    if (angle < mFrontAngle)
    {
        f32 left = mfSectorMatrix[0][0] * sine + mfSectorMatrix[0][1] * cosine;
        f32 right = mfSectorMatrix[0][2] * sine + mfSectorMatrix[0][3] * cosine;
        f32 center = 0.0f;
        if (numOutputChannels == 6)
        {
            // Move the part both sides share to the center speaker.
            if (left < right)
                center = left;
            else
                center = right;
            center *= centerLevel;
            left -= center;
            right -= center;
            center *= mFrontProjection;
        }
        const f32 magnitude = sqrtf(left * left + right * right + center * center);
        left /= magnitude;
        right /= magnitude;
        center /= magnitude;
        mLevel[0] += left * radius;
        mLevel[1] += right * radius;
        mLevel[4] += center * radius;
    }
    else if (angle < mRearAngle)
    {
        f32 gainA = mfSectorMatrix[1][0] * sine + mfSectorMatrix[1][1] * cosine;
        f32 gainB = mfSectorMatrix[1][2] * sine + mfSectorMatrix[1][3] * cosine;
        const f32 magnitude = sqrtf(gainA * gainA + gainB * gainB);
        gainA /= magnitude;
        gainB /= magnitude;
        mLevel[1] += gainA * radius;
        mLevel[3] += gainB * radius;
    }
    else if (angle < 6.2831855f - mRearAngle)
    {
        f32 gainA = mfSectorMatrix[2][0] * sine + mfSectorMatrix[2][1] * cosine;
        f32 gainB = mfSectorMatrix[2][2] * sine + mfSectorMatrix[2][3] * cosine;
        const f32 magnitude = sqrtf(gainA * gainA + gainB * gainB);
        gainA /= magnitude;
        gainB /= magnitude;
        mLevel[3] += gainA * radius;
        mLevel[2] += gainB * radius;
    }
    else
    {
        f32 gainA = mfSectorMatrix[3][0] * sine + mfSectorMatrix[3][1] * cosine;
        f32 gainB = mfSectorMatrix[3][2] * sine + mfSectorMatrix[3][3] * cosine;
        const f32 magnitude = sqrtf(gainA * gainA + gainB * gainB);
        gainA /= magnitude;
        gainB /= magnitude;
        mLevel[2] += gainA * radius;
        mLevel[0] += gainB * radius;
    }

    // Constant power, then the main level.
    f32 scale = 1.0f / sqrtf(mLevel[0] * mLevel[0] + mLevel[1] * mLevel[1] + mLevel[2] * mLevel[2]
                             + mLevel[3] * mLevel[3] + mLevel[4] * mLevel[4]);
    scale *= mainLevel;
    mLevel[0] *= scale;
    mLevel[1] *= scale;
    mLevel[2] *= scale;
    mLevel[3] *= scale;
    mLevel[4] *= scale;
}

// -------------------------------------------------------------------------------------
// RampPanOutput @0x82B99D18 -- de-clicked apply of freshly-computed levels: ramp each
// output channel from its previous level (pOldLevel, snapshotted by Process before
// ComputeLevels) toward the new mLevel over the 64-sample window via CopyWithGainRamp.
// The internal level order is remapped to WAV channel order (6-ch: ch1<-4, ch2<-1, ...).
// -------------------------------------------------------------------------------------
void Pan2D::RampPanOutput(SampleBuffer *pDstSampleBuffer, SampleBuffer *pSrcSampleBuffer, f32 *oldLevels)
{
    f32 increments[6];
    const u32 numOutputChannels = GetOutputChannels();
    for (u32 i = 0; i < numOutputChannels; ++i)
        increments[i] = (mLevel[i] - oldLevels[i]) * (1.0f / 64.0f); // 0x820ADC00

    f32 *pSrc = pSrcSampleBuffer->LockChannel(0);

    if (numOutputChannels == 6)
    {
        CopyWithGainRamp(pDstSampleBuffer->LockChannel(0), pSrc, oldLevels[0], increments[0], 256);
        CopyWithGainRamp(pDstSampleBuffer->LockChannel(1), pSrc, oldLevels[4], increments[4], 256);
        CopyWithGainRamp(pDstSampleBuffer->LockChannel(2), pSrc, oldLevels[1], increments[1], 256);
        CopyWithGainRamp(pDstSampleBuffer->LockChannel(3), pSrc, oldLevels[2], increments[2], 256);
        CopyWithGainRamp(pDstSampleBuffer->LockChannel(4), pSrc, oldLevels[3], increments[3], 256);
        CopyWithGainRamp(pDstSampleBuffer->LockChannel(5), pSrc, oldLevels[5], increments[5], 256);
    }
    else if (numOutputChannels == 4)
    {
        CopyWithGainRamp(pDstSampleBuffer->LockChannel(0), pSrc, oldLevels[0], increments[0], 256);
        CopyWithGainRamp(pDstSampleBuffer->LockChannel(1), pSrc, oldLevels[1], increments[1], 256);
        CopyWithGainRamp(pDstSampleBuffer->LockChannel(2), pSrc, oldLevels[2], increments[2], 256);
        CopyWithGainRamp(pDstSampleBuffer->LockChannel(3), pSrc, oldLevels[3], increments[3], 256);
    }
    else
    {
        CopyWithGainRamp(pDstSampleBuffer->LockChannel(0), pSrc, oldLevels[0], increments[0], 256);
        CopyWithGainRamp(pDstSampleBuffer->LockChannel(1), pSrc, oldLevels[1], increments[1], 256);
    }
}

// -------------------------------------------------------------------------------------
// Process @0x82B99ED8 -- the per-frame panner. On `recompute`, refresh the omnidirectional
// and per-channel levels. If the (radians) azimuth and the radius/spread/gain/LFE inputs are
// unchanged since last frame, fast-path: copy the cached levels straight through
// (CopyWithGain). Otherwise recompute and de-click-ramp from the previous levels
// (RampPanOutput). Finally ping-pong the context's src/dst channel-buffer slots.
// -------------------------------------------------------------------------------------
BufferStatus Pan2D::Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity)
{
    Pan2D *self = static_cast<Pan2D *>(pPlugIn);
    if (discontinuity)
    {
        self->ComputeZeroRadiusLevels();
        self->ComputeLevels();
    }

    const u32 numOutputChannels = self->GetOutputChannels();
    const f32 azimuth = self->mAttribute[ATTRIBUTE_SETAZIMUTH].f32 * 0.017453292f;
    const f32 radius = self->mAttribute[ATTRIBUTE_SETRADIUS].f32;
    const f32 centerLevel = self->mAttribute[ATTRIBUTE_SETCENTERLEVEL].f32;
    const f32 mainLevel = self->mAttribute[ATTRIBUTE_SETMAINLEVEL].f32;
    const f32 lfeLevel = self->mAttribute[ATTRIBUTE_SETLFELEVEL].f32;
    SampleBuffer *pSrcSampleBuffer = pMixer->mpSrcBuffer;
    SampleBuffer *pDstSampleBuffer = pMixer->mpDstBuffer;

    if (azimuth != self->mPreviousAzimuth || radius != self->mPreviousRadius
        || centerLevel != self->mPreviousCenterLevel || mainLevel != self->mPreviousMainLevel
        || lfeLevel != self->mPreviousLfeLevel)
    {
        if (centerLevel != self->mPreviousCenterLevel)
            self->ComputeZeroRadiusLevels();

        f32 oldLevels[6];
        for (u32 i = 0; i < numOutputChannels; ++i)
            oldLevels[i] = self->mLevel[i];

        self->ComputeLevels();

        self->mPreviousAzimuth = azimuth;
        self->mPreviousRadius = radius;
        self->mPreviousCenterLevel = centerLevel;
        self->mPreviousMainLevel = mainLevel;
        self->mPreviousLfeLevel = lfeLevel;

        self->RampPanOutput(pDstSampleBuffer, pSrcSampleBuffer, oldLevels);
    }
    else
    {
        f32 *pSrc = pSrcSampleBuffer->LockChannel(0);

        if (numOutputChannels == 6)
        {
            CopyWithGain(pDstSampleBuffer->LockChannel(0), pSrc, self->mLevel[0], 256);
            CopyWithGain(pDstSampleBuffer->LockChannel(1), pSrc, self->mLevel[4], 256);
            CopyWithGain(pDstSampleBuffer->LockChannel(2), pSrc, self->mLevel[1], 256);
            CopyWithGain(pDstSampleBuffer->LockChannel(3), pSrc, self->mLevel[2], 256);
            CopyWithGain(pDstSampleBuffer->LockChannel(4), pSrc, self->mLevel[3], 256);
            CopyWithGain(pDstSampleBuffer->LockChannel(5), pSrc, self->mLevel[5], 256);
        }
        else if (numOutputChannels == 4)
        {
            CopyWithGain(pDstSampleBuffer->LockChannel(0), pSrc, self->mLevel[0], 256);
            CopyWithGain(pDstSampleBuffer->LockChannel(1), pSrc, self->mLevel[1], 256);
            CopyWithGain(pDstSampleBuffer->LockChannel(2), pSrc, self->mLevel[2], 256);
            CopyWithGain(pDstSampleBuffer->LockChannel(3), pSrc, self->mLevel[3], 256);
        }
        else
        {
            CopyWithGain(pDstSampleBuffer->LockChannel(0), pSrc, self->mLevel[0], 256);
            CopyWithGain(pDstSampleBuffer->LockChannel(1), pSrc, self->mLevel[1], 256);
        }
    }

    pMixer->SwapBuffers();
    return BUFFERSTATUS_AVAILABLE;
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82BA34A0 -- placement-init a Pan2D over `self`. `pConfig` (optional) is
// the {front half-angle, rear half-angle} pair (degrees); when null the defaults apply.
// -------------------------------------------------------------------------------------
bool Pan2D::CreateInstance(PlugIn *pPlugIn, void *pConstructorParams)
{
    Pan2D *self = static_cast<Pan2D *>(pPlugIn);
    Initialize(self, reinterpret_cast<uintptr_t>(self->mAttribute) - reinterpret_cast<uintptr_t>(self));

    if (pConstructorParams)
    {
        const ConstructorParams *pParams = static_cast<const ConstructorParams *>(pConstructorParams);
        const f32 frontAngle = pParams->frontAngle;
        const f32 rearAngle = pParams->rearAngle;
        self->mConstructorFrontAngle = frontAngle;
        self->mConstructorRearAngle = rearAngle;
        self->mConstructorPresent = 1;
    }
    else
    {
        self->mConstructorPresent = 0;
    }

    self->mAttribute[ATTRIBUTE_SETAZIMUTH].f32 = self->mPreviousAzimuth = 0.0f;
    self->mAttribute[ATTRIBUTE_SETLFELEVEL].f32 = self->mPreviousLfeLevel = 0.0f;
    self->mAttribute[ATTRIBUTE_SETRADIUS].f32 = self->mPreviousRadius = 1.0f;
    self->mAttribute[ATTRIBUTE_SETCENTERLEVEL].f32 = self->mPreviousCenterLevel = 1.0f;
    self->mAttribute[ATTRIBUTE_SETMAINLEVEL].f32 = self->mPreviousMainLevel = 1.0f;

    self->SpeakerConfig();
    return true;
}

} // namespace core
} // namespace audio
} // namespace rw
