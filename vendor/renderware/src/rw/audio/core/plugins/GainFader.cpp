// =====================================================================================
// rw::audio::core::GainFader bodies -- the timed gain-fade plug-in.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store/branch (decode report
// progress/scratch_dossiers/gainfader_lowpassbutterworth_decode_codex.md). The vendor
// gainfader.h supplies the authoritative names and matches the layout member-for-member.
//   GetSize          @0x82B97360 -- console 0x70; host sizeof (the stage carve)
//   CreateInstance   @0x82BA2C08 -- store-for-store
//   Process          @0x82B97378 -- branch-for-branch
//   EventEvent       @0x82BA2C50 -- vt[1]; EVENT_STARTFADE only
//   StartFadeHandler @0x82B9DF18 -- the deferred replay
// See plugins/GainFader.h for the byte-exact layout.
//
// The three fade CURVES are the already-committed shared kernels in MixKernels
// (GainVectorLinearAmplitude @0x82B69938 / GainVectorLinearPower @0x82B69AB0 /
// GainVectorSine @0x82B69C30) -- this plug-in is their only consumer on the committed
// surface, so wiring it up also lights those bodies for the first time.
// =====================================================================================

#include "rw/audio/core/plugins/GainFader.h"
#include "rw/audio/core/Mixer.h"      // the process context (mdStreamTime, src/dst, mpFormat)
#include "rw/audio/core/MixKernels.h" // the three GainVector* fade curves

#include <xtl.h>
#include <vectorintrinsics.h>
#include <new> // placement new (the vtable install in CreateInstance)

namespace rw
{
namespace audio
{
namespace core
{

// off_8217F3E4 -- the GainFader v-table (slots: ReleaseEvent / EventEvent /
// complete-dtor / vector-deleting-dtor). Installed by the compiler here; modelled as an
// honest placeholder only for the teardown reinstall convention the siblings use.
static void *const KGF_BasePlugInVTable = 0;   // off_820AA810

static const f32 KF_ZERO = 0.0f;   // flt_82001CC0


namespace
{
    // The console's fctiwz: truncate toward zero. CONSOLE-SEMANTICS NOTE: fctiwz saturates
    // on NaN/out-of-range where a C++ cast is undefined; over this plug-in's real domain
    // (finite sample rates and fade times) the two agree exactly.
    inline s32 PpcFctiwz(f64 adValue) { return static_cast<s32>(adValue); }
}

// off_82F8CC50 -- the "GainFader" runtime descriptor, REAL (record dump in
// progress/scratch_dossiers/plugindesc_layout_codex.md, re-read byte-for-byte by the
// GainFader decode). Metadata FLAG'd null per the descriptor-wave convention.
static PlugInDescRunTime g_GainFaderDesc = {
    "GainFader",
    reinterpret_cast<void *>(&GainFader::GetSize),        // @0x82B97360
    &GainFader::CreateInstance, // @0x82BA2C08
    0,
    reinterpret_cast<void *>(&GainFader::Process),        // @0x82B97378
    0, 0, 0, 0,
    0,
    0x47614630u,       // 'GaF0'
    4, 0, 1, 1, 0, 0,
    0
};

// -------------------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B97368 -- return &off_82F8CC50.
// -------------------------------------------------------------------------------------
char **GainFader::GetPlugInDescRunTime()
{
    return reinterpret_cast<char **>(&g_GainFaderDesc);
}

// -------------------------------------------------------------------------------------
// GetSize @0x82B97360 -- li r3, 0x70 ; blr
// -------------------------------------------------------------------------------------
int GainFader::GetSize()
{
    // X360-LITERAL TRAP (the stage-carve audit): the console immediate under-allocates the
    // widened host object -- GetSize is the stage factory's allocation stride, so return
    // host sizeof (the RawPuller2/Send/Rechannel precedent).
    return static_cast<int>(sizeof(GainFader));   // X360: li r3, 0x70 (112)
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82BA2C08 -- placement-init. Opens at unity gain, with no request
// outstanding and the fade already "finished" (so Process holds at mLastGain until an
// EVENT_STARTFADE arrives). The console's first store, guarded by its null test, installs
// the vtable; on the host that is the placement construction of GainFader over the stage
// memory (default-init writes only the vptr), the GainArray / Dac / SubMix precedent.
// Every following store dereferences self, so null is not a supported input.
// -------------------------------------------------------------------------------------
bool GainFader::CreateInstance(PlugIn* instance, void* /*context*/)
{
    GainFader* self = static_cast<GainFader*>(instance);
    if (self)
        ::new (static_cast<void *>(self)) GainFader;
    self->mLastGain = 1.0f;                                     // stfs +0x64
    self->mpAttribute = &self->mAttribute[0];                     // stw  +0x0C
    self->mAttribute[ATTRIBUTE_GETCURRENTGAIN].f32 = 1.0f;  // stfs +0x28
    self->mUnservicedRequest = 0;                                 // stb  +0x68
    self->mFadeState = FADESTATE_FINISHED;                        // stb  +0x69
    return true;
}

// -------------------------------------------------------------------------------------
// EventEvent @0x82BA2C50 (vt[1]) -- queue a fade. Only EVENT_STARTFADE (0) is accepted;
// every other id returns immediately WITHOUT touching the ring (`bnelr`).
//
// The caller's StartFadeParams block carries fadeType as a FLOAT; the console truncates it
// with fctiwz on the way into the command record. No capacity/bounds check exists here --
// faithfully reproduced.
// -------------------------------------------------------------------------------------
void GainFader::EventEvent(int aiEventId, void *apParam)
{
    // The native event entry reads the owning System before testing the event ID.
    System *lpSystem = GetSystem();
    if (aiEventId != EVENT_STARTFADE)
        return;
    const u32 luCursor = lpSystem->muDeferredRingCursor;         // lwz +0x10B8
    StartFadeCommand *lpCommand =
        reinterpret_cast<StartFadeCommand *>(lpSystem->mpDeferredRingBase + luCursor);

    // RECORD STRIDE (X360-literal trap): the console `addi r9,r9,0x20` IS its own
    // sizeof(StartFadeCommand). On the host the widened pointers make the record larger,
    // and ExecuteCommands advances by the handler's RETURN -- StartFadeHandler likewise
    // returns sizeof(StartFadeCommand) -- so the enqueue stride must be the HOST sizeof.
    // The cursor is advanced before the fields are written, exactly as the asm orders it.
    lpSystem->muDeferredRingCursor =
        luCursor + static_cast<u32>(sizeof(StartFadeCommand));   // X360: cursor += 0x20

    const StartFadeParams *lpParams = static_cast<const StartFadeParams *>(apParam);
    lpCommand->handler = &GainFader::StartFadeHandler;         // stw +0x00
    lpCommand->pObject = this;                                  // stw +0x04
    lpCommand->startTime = lpParams->startTime;                  // lfd/stfd +0x08
    lpCommand->fadeTime = lpParams->fadeTime;                    // lfs/stfs +0x10
    lpCommand->endGain = lpParams->endGain;                      // lfs/stfs +0x14
    lpCommand->fadeType = PpcFctiwz(lpParams->fadeType);         // fctiwz/stfiwx +0x18
    return;                                                     // (console forms none)
}

// -------------------------------------------------------------------------------------
// StartFadeHandler @0x82B9DF18 -- the deferred replay.
//
// A fade with BOTH a zero start time AND a zero duration is not a fade at all: it is an
// immediate jump to endGain, so it lands straight in mLastGain and finishes. Anything else
// is latched as the pending Request for the next Process to service. Both compares are
// ordered (fcmpu + bne), so a NaN in either field takes the real-fade path.
// -------------------------------------------------------------------------------------
int GainFader::StartFadeHandler(Command *apCommand)
{
    StartFadeCommand *lpCommand = static_cast<StartFadeCommand *>(apCommand);
    GainFader *lpSelf = static_cast<GainFader *>(lpCommand->pObject);

    if (lpCommand->startTime == 0.0 && lpCommand->fadeTime == 0.0f)
    {
        lpSelf->mLastGain = lpCommand->endGain;      // stfs +0x64
        lpSelf->mFadeState = FADESTATE_FINISHED;     // stb  +0x69
        lpSelf->mUnservicedRequest = 0;
    }
    else
    {
        lpSelf->mLastRequest.startTime = lpCommand->startTime; // stfd +0x30
        lpSelf->mLastRequest.fadeTime = lpCommand->fadeTime;   // stfs +0x38
        lpSelf->mLastRequest.endGain = lpCommand->endGain;     // stfs +0x3C
        lpSelf->mLastRequest.fadeType = lpCommand->fadeType;   // stw  +0x40
        lpSelf->mUnservicedRequest = 1;
    }

    // The command consumer advances by the same record size as the producer.
    return sizeof(*lpCommand);
}

// -------------------------------------------------------------------------------------
// Process @0x82B97378 -- build this frame's per-sample gain vector and apply it.
// r5 (discontinuity) is unused; every exit returns BUFFERSTATUS_AVAILABLE (1).
//
// Three stages: service any outstanding request, arm a pending fade once its start time is
// within the frame, then either render the fade curve or hold flat at mLastGain. The gain
// vector is built in the DESTINATION buffer as scratch and applied IN PLACE to the source;
// this plug-in does NOT swap the buffer slots.
// -------------------------------------------------------------------------------------
// X360 audio PDB: VectorProductInPlace(float *__restrict pSrc1Dst, float *__restrict pSrc2, int numSamples), inline, 132 bytes. The bottom-tested
// loop over the sample index gives that size; ARTIST expands it at 0x82B97570. It does not match yet: ARTIST bases the
// sample pointer on the third vector of a group (0x82B9756C), this form on the second.
static inline void VectorProductInPlace(f32 *__restrict pSrc1Dst, f32 *__restrict pSrc2, int numSamples)
{
    f32 *pDst = pSrc1Dst;
    int i = 0;
    do
    {
        *reinterpret_cast<__vector4 *>(&pDst[i]) = __vmulfp(*reinterpret_cast<__vector4 *>(&pSrc2[i]), *reinterpret_cast<__vector4 *>(&pSrc1Dst[i]));
        *reinterpret_cast<__vector4 *>(&pDst[i + 4]) = __vmulfp(*reinterpret_cast<__vector4 *>(&pSrc2[i + 4]), *reinterpret_cast<__vector4 *>(&pSrc1Dst[i + 4]));
        *reinterpret_cast<__vector4 *>(&pDst[i + 8]) = __vmulfp(*reinterpret_cast<__vector4 *>(&pSrc2[i + 8]), *reinterpret_cast<__vector4 *>(&pSrc1Dst[i + 8]));
        *reinterpret_cast<__vector4 *>(&pDst[i + 12]) = __vmulfp(*reinterpret_cast<__vector4 *>(&pSrc2[i + 12]), *reinterpret_cast<__vector4 *>(&pSrc1Dst[i + 12]));
        i += 16;
    } while (i < numSamples);
}

int GainFader::Process(GainFader *self, AudioProcessContext *ctx, bool /*discontinuity*/)
{
    const f32 lfSampleRate = ctx->mpFormat->mfSampleRate;

    // Adopt the latched request.
    if (self->mUnservicedRequest == 1)
    {
        self->mStartGain = self->mLastGain;
        self->mStartTime = self->mLastRequest.startTime;
        self->mFadeTime = self->mLastRequest.fadeTime;
        self->mEndGain = self->mLastRequest.endGain;
        self->mFadeType = static_cast<u8>(self->mLastRequest.fadeType);
        self->mFadeSamplesTotal = static_cast<s32>(self->mFadeTime * lfSampleRate);
        if (self->mFadeSamplesTotal <= 0)
            self->mFadeSamplesTotal = 1;
        self->mFadeState = FADESTATE_PENDING;
        self->mUnservicedRequest = 0;
    }

    // Arm the pending fade when it starts before the end of this frame. A start time of zero
    // means now.
    if (self->mFadeState == FADESTATE_PENDING)
    {
        f64 ldTimeUntilStart = 0.0;
        if (self->mStartTime != 0.0)
            ldTimeUntilStart = self->mStartTime - ctx->mdStreamTime;

        const s32 liSamplesUntilStart = static_cast<s32>(ldTimeUntilStart * lfSampleRate);
        if (liSamplesUntilStart < 256)
        {
            self->mCurrentFadeSample = -liSamplesUntilStart;
            if (self->mCurrentFadeSample <= self->mFadeSamplesTotal - 1)
            {
                if (self->mCurrentFadeSample > 0)
                    self->mCurrentFadeSample = 0;
                self->mFadeState = FADESTATE_FADING;
            }
            else
            {
                self->mFadeState = FADESTATE_FINISHED;
            }
        }
    }

    // Render the gain curve into the destination buffer.
    SampleBuffer *lpSrc = ctx->mpSrcBuffer;
    f32 *lpGainVector = ctx->mpDstBuffer->LockChannel(0);

    if (self->mFadeState == FADESTATE_FINISHED || self->mFadeState == FADESTATE_PENDING)
    {
        if (self->mLastGain == 1.0f)
            return 1;

        for (s32 liSample = 0; liSample < 256; ++liSample)
            lpGainVector[liSample] = self->mLastGain;
    }
    else
    {
        // Any type but the first two selects the sine curve.
        if (self->mFadeType == FADETYPE_LINEARAMPLITUDE)
        {
            GainVectorLinearAmplitude(lpGainVector, 256, self->mStartGain, self->mEndGain,
                                      self->mCurrentFadeSample, self->mFadeSamplesTotal);
        }
        else if (self->mFadeType == FADETYPE_LINEARPOWER)
        {
            GainVectorLinearPower(lpGainVector, 256, self->mStartGain, self->mEndGain,
                                  self->mCurrentFadeSample, self->mFadeSamplesTotal);
        }
        else
        {
            GainVectorSine(lpGainVector, 256, self->mStartGain, self->mEndGain,
                           self->mCurrentFadeSample, self->mFadeSamplesTotal);
        }

        self->mCurrentFadeSample += 256;
        if (self->mCurrentFadeSample >= self->mFadeSamplesTotal)
            self->mFadeState = FADESTATE_FINISHED;
    }

    // Apply it to every source channel.
    for (u32 luChannel = 0; luChannel < self->GetInputChannels(); ++luChannel)
    {
        VectorProductInPlace(lpSrc->LockChannel(luChannel), lpGainVector, 256);
    }

    // The frame's last gain becomes the hold level and the readable attribute.
    self->mLastGain = lpGainVector[255];
    self->mAttribute[ATTRIBUTE_GETCURRENTGAIN].f32 = self->mLastGain;
    return 1;   // BUFFERSTATUS_AVAILABLE
}

} // namespace core
} // namespace audio
} // namespace rw
