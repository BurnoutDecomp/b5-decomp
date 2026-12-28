// =====================================================================================
// rw::audio::core::Pan2D1 -- the "Pan2D1" spatial (2D) panner plug-in bodies.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (PowerPC); the asm is authoritative for every
// store and branch. See plugins/Pan2D1.h for the byte-exact layout and the per-function X360
// addresses. All maths here is scalar (fadds/fmuls/fmadds/fsqrts/fdivs + cos/sin/atan2/floor);
// the rodata immediates are ordinary constants (pi, 1/2pi, 1/64, deg->rad), reproduced below.
//
// This file also carries Pan2D1::Speaker::Set (a distinct ledger TU) -- its body is unchanged.
// =====================================================================================

#include "rw/audio/core/plugins/Pan2D1.h"
#include "rw/audio/core/MixKernels.h" // CopyWithGain / MixWithGain / CopyWithGainRamp / MixWithGainRamp
#include "rw/audio/core/PlugIn.h"     // PlugInDescRunTime (the real descriptor record)

#include <math.h>
#include <cstddef> // offsetof

namespace rw
{
namespace audio
{
namespace core
{

void Pan2D1::Speaker::Set(f32 angle)
{
    x = cosf(angle);
    y = sinf(angle);
}

inline void Pan2D1::Emitter::Set(f32 newX, f32 newY)
{
    x = newX;
    y = newY;
    dist = x * x + y * y;
    if (dist > 1.0f)
    {
        const f32 scale = 1.0f / sqrtf(dist);
        dist = 1.0f;
        x *= scale;
        y *= scale;
    }
}

inline void Pan2D1::Emitter::ComputeAngle()
{
    angle = atan2f(y, x);
}


f32 Pan2D1::mDefaultConstructorFrontAngle = 45.0f; // 0x82F8EFEC
f32 Pan2D1::mDefaultConstructorRearAngle = 135.0f; // 0x82F8EFF0
f32 Pan2D1::mDefaultConstructorNormMode = 2.0f;    // 0x82F8EFF4

static PlugInDescRunTime g_Pan2D1Desc = {
    "Pan2D1",
    reinterpret_cast<void *>(&Pan2D1::GetSize),        // @0x82B982C8
    &Pan2D1::CreateInstance, // @0x82BA3540
    0,
    reinterpret_cast<void *>(&Pan2D1::Process),     // @0x82B997C8
    0, 0, 0, 0,
    0,
    0x506E3231u,       // 'Pn21'
    4, 3, 7, 0, 0, 0,
    0
};

// ---------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B98748 -- return the address of the registered descriptor record
// (its label is the string "Pan2D1").
//   return &off_82F8F140;
// ---------------------------------------------------------------------------
char **Pan2D1::GetPlugInDescRunTime()
{
    return reinterpret_cast<char **>(&g_Pan2D1Desc); // &off_82F8F140
}

// ---------------------------------------------------------------------------
// GetSize @0x82B982C8 -- the plug-in instance footprint.
//   li r3, 0x1B8
// ---------------------------------------------------------------------------
int Pan2D1::GetSize()
{
    // X360-LITERAL TRAP (the stage-carve audit): the console immediate under-allocates the
    // widened host object -- GetSize is the stage factory's allocation stride, so return
    // host sizeof (the RawPuller2/Send/Rechannel precedent).
    return static_cast<int>(sizeof(Pan2D1));   // X360: li r3, 0x1B8 (440)
}

// 0x82BA3540. Six channels are panned as five: the LFE channel has its own level.
bool Pan2D1::CreateInstance(PlugIn *pPlugIn, void *pConstructorParams)
{
    Pan2D1 *pThis = static_cast<Pan2D1 *>(pPlugIn);
    f32 normalizationMode;
    Initialize<Pan2D1>(pThis, reinterpret_cast<uintptr_t>(pThis->mAttribute) - reinterpret_cast<uintptr_t>(pThis));

    pThis->mNumEmitters = pThis->GetInputChannels() == 6 ? 5 : pThis->GetInputChannels();
    pThis->mNumSpeakers = pThis->GetOutputChannels() == 6 ? 5 : pThis->GetOutputChannels();

    if (pConstructorParams)
    {
        ConstructorParams *pParams = static_cast<ConstructorParams *>(pConstructorParams);
        pThis->mConstructorFrontAngle = pParams->frontAngle * 0.017453292f;
        pThis->mConstructorRearAngle = pParams->rearAngle * 0.017453292f;
        normalizationMode = pParams->normalizationMode;
    }
    else
    {
        pThis->mConstructorFrontAngle = mDefaultConstructorFrontAngle * 0.017453292f;
        pThis->mConstructorRearAngle = mDefaultConstructorRearAngle * 0.017453292f;
        normalizationMode = mDefaultConstructorNormMode;
    }

    if (normalizationMode == static_cast<f32>(NORMALIZATIONMODE_UNIT))
        pThis->mNormalizationFactor = 1.0f;
    else if (normalizationMode == static_cast<f32>(NORMALIZATIONMODE_NUM_INPUT_CHANNELS))
        pThis->mNormalizationFactor = 1.0f / static_cast<f32>(pThis->mNumEmitters);
    else if (normalizationMode == static_cast<f32>(NORMALIZATIONMODE_SQRT_NUM_INPUT_CHANNELS))
        pThis->mNormalizationFactor = 1.0f / sqrtf(static_cast<f32>(pThis->mNumEmitters));

    pThis->mPreviousPanAngle = 0.0f;
    pThis->mAttribute[ATTRIBUTE_SETPANANGLE].f32 = 0.0f;
    pThis->mPreviousPanDistance = 1.0f;
    pThis->mAttribute[ATTRIBUTE_SETPANDISTANCE].f32 = 1.0f;
    pThis->mPreviousPanSize = 1.0f;
    pThis->mAttribute[ATTRIBUTE_SETPANSIZE].f32 = 1.0f;
    pThis->mPreviousPanTwist = 0.0f;
    pThis->mAttribute[ATTRIBUTE_SETPANTWIST].f32 = 0.0f;
    pThis->mPreviousCenterLevel = 1.0f;
    pThis->mAttribute[ATTRIBUTE_SETCENTERLEVEL].f32 = 1.0f;
    pThis->mPreviousMainLevel = 1.0f;
    pThis->mAttribute[ATTRIBUTE_SETMAINLEVEL].f32 = 1.0f;
    pThis->mPreviousLfeLevel = 0.0f;
    pThis->mAttribute[ATTRIBUTE_SETLFELEVEL].f32 = 0.0f;

    pThis->SpeakerConfig();
    return true;
}

inline void Pan2D1::ComputeTransform(f32 (*xform)[2], Speaker &startSpeaker, Speaker &endSpeaker)
{
    const f32 startY = startSpeaker.y;
    const f32 startX = startSpeaker.x;
    const f32 endY = endSpeaker.y;
    const f32 endX = endSpeaker.x;
    const f32 scale = 1.0f / (endX * startY - endY * startX);

    xform[0][0] = scale * endX;
    xform[0][1] = -(scale * endY);
    xform[1][0] = -(scale * startX);
    xform[1][1] = scale * startY;
}

// 0x82B98758
void Pan2D1::SpeakerConfig()
{
    mFrontProjection = cosf(mConstructorFrontAngle) * 2.0f;

    mSpeakers[FRONTLEFT].Set(mConstructorFrontAngle);
    mSpeakers[FRONTRIGHT].Set(-mConstructorFrontAngle);
    mSpeakers[REARLEFT].Set(mConstructorRearAngle);
    mSpeakers[REARRIGHT].Set(-mConstructorRearAngle);
    mSpeakers[CENTER].x = 1.0f;
    mSpeakers[CENTER].y = 0.0f;

    ComputeTransform(mFrontXForm, mSpeakers[FRONTRIGHT], mSpeakers[FRONTLEFT]);
    ComputeTransform(mLeftXForm, mSpeakers[FRONTLEFT], mSpeakers[REARLEFT]);
    ComputeTransform(mRearXForm, mSpeakers[REARLEFT], mSpeakers[REARRIGHT]);
    ComputeTransform(mRightXForm, mSpeakers[REARRIGHT], mSpeakers[FRONTRIGHT]);
}

// 0x82B98900
void Pan2D1::EmitterConfig()
{
    f32 panAngle = mAttribute[ATTRIBUTE_SETPANANGLE].f32 * -0.017453292f /* 0x82006D74 */;
    f32 panDistance = mAttribute[ATTRIBUTE_SETPANDISTANCE].f32;
    f32 panSize = mAttribute[ATTRIBUTE_SETPANSIZE].f32;
    f32 panTwist = mAttribute[ATTRIBUTE_SETPANTWIST].f32 * -0.017453292f;
    f32 centerX = cosf(panAngle) * panDistance;
    f32 centerY = sinf(panAngle) * panDistance;
    f32 angle;
    f32 x;
    f32 y;

    switch (mNumEmitters)
    {
        case 1:
            mEmitters[0].Set(centerX, centerY);
            if (panDistance <= 0.0f)
                panAngle += 3.1415927f /* 0x8215A980 */;
            mEmitters[0].angle = panAngle;
            break;

        case 2:
            angle = panTwist + panAngle + 1.5707964f /* 0x82047B38 */;
            x = cosf(angle) * panSize;
            y = sinf(angle) * panSize;
            mEmitters[0].Set(x + centerX, y + centerY);
            mEmitters[0].ComputeAngle();
            mEmitters[1].Set(centerX - x, centerY - y);
            mEmitters[1].ComputeAngle();
            break;

        case 5:
            angle = panTwist + panAngle;
            x = cosf(angle) * panSize;
            y = sinf(angle) * panSize;
            mEmitters[CENTER].Set(x + centerX, y + centerY);
            mEmitters[CENTER].ComputeAngle();
            // fall through

        case 4:
        {
            int frontRight;
            int rearLeft;
            int rearRight;
            if (mNumEmitters == 4)
            {
                frontRight = 1;
                rearLeft = 2;
                rearRight = 3;
            }
            else
            {
                frontRight = 2;
                rearLeft = 3;
                rearRight = 4;
            }

            angle = panAngle + (mConstructorFrontAngle + panTwist);
            x = cosf(angle) * panSize;
            y = sinf(angle) * panSize;
            mEmitters[0].Set(x + centerX, y + centerY);
            mEmitters[0].ComputeAngle();

            angle = panTwist + panAngle - mConstructorFrontAngle;
            x = cosf(angle) * panSize;
            y = sinf(angle) * panSize;
            mEmitters[frontRight].Set(x + centerX, y + centerY);
            mEmitters[frontRight].ComputeAngle();

            angle = panAngle + (mConstructorRearAngle + panTwist);
            x = cosf(angle) * panSize;
            y = sinf(angle) * panSize;
            mEmitters[rearLeft].Set(x + centerX, y + centerY);
            mEmitters[rearLeft].ComputeAngle();

            angle = panTwist + panAngle - mConstructorRearAngle;
            x = cosf(angle) * panSize;
            y = sinf(angle) * panSize;
            mEmitters[rearRight].Set(x + centerX, y + centerY);
            mEmitters[rearRight].ComputeAngle();
            break;
        }
    }
}

// 0x82B98DB8. Inside the circle every speaker takes a share that falls with its distance.
void Pan2D1::ComputeInteriorTerm(int emitter)
{
    f32 x = mEmitters[emitter].x;
    f32 y = mEmitters[emitter].y;
    f32 dx = mSpeakers[FRONTLEFT].x - x;
    f32 dy = mSpeakers[FRONTLEFT].y - y;
    f32 frontLeft = 1.0f - sqrtf(dx * dx + dy * dy) * 0.5f;
    dx = mSpeakers[FRONTRIGHT].x - x;
    dy = mSpeakers[FRONTRIGHT].y - y;
    f32 frontRight = 1.0f - sqrtf(dx * dx + dy * dy) * 0.5f;
    dx = mSpeakers[REARLEFT].x - x;
    dy = mSpeakers[REARLEFT].y - y;
    f32 rearLeft = 1.0f - sqrtf(dx * dx + dy * dy) * 0.5f;
    dx = mSpeakers[REARRIGHT].x - x;
    dy = mSpeakers[REARRIGHT].y - y;
    f32 rearRight = 1.0f - sqrtf(dx * dx + dy * dy) * 0.5f;
    f32 center = 0.0f;

    f32 front = (x + 1.0f) * 0.5f;
    if (fabsf(front) < 0.0005f)
        front = 0.0f;
    f32 rear = 1.0f - front;
    if (fabsf(rear) < 0.0005f)
        rear = 0.0f;

    f32 scale;
    if (mNumSpeakers == 5)
    {
        dx = mSpeakers[CENTER].x - x;
        dy = mSpeakers[CENTER].y - y;
        center = (1.0f - sqrtf(dx * dx + dy * dy) * 0.5f) * mAttribute[ATTRIBUTE_SETCENTERLEVEL].f32;
        scale = sqrtf(front / (center * center + (frontLeft * frontLeft + frontRight * frontRight)));
        frontLeft *= scale;
        frontRight *= scale;
        center *= scale;
    }
    else
    {
        scale = sqrtf(front / (frontLeft * frontLeft + frontRight * frontRight));
        frontLeft *= scale;
        frontRight *= scale;
    }

    scale = sqrtf(rear / (rearLeft * rearLeft + rearRight * rearRight));
    rearLeft *= scale;
    rearRight *= scale;

    f32 interior = sqrtf(1.0f - mEmitters[emitter].dist * mEmitters[emitter].dist);
    mLevel[emitter][FRONTLEFT] = frontLeft * interior;
    mLevel[emitter][FRONTRIGHT] = frontRight * interior;
    mLevel[emitter][CENTER] = center * interior;
    mLevel[emitter][REARLEFT] = rearLeft * interior;
    mLevel[emitter][REARRIGHT] = rearRight * interior;
}

// 0x82B98F78. On the perimeter only the two speakers around the emitter's angle are fed.
void Pan2D1::ComputePerimeterTerm(int emitter)
{
    Emitter *pEmitter = &mEmitters[emitter];
    f32 angle = (pEmitter->angle + mConstructorFrontAngle) * 0.15915494f /* 0x82001C90 */;
    angle -= floorf(angle);
    angle = angle * 6.2831855f /* 0x82001C94 */ - mConstructorFrontAngle;

    f32 sinAngle = sinf(angle);
    f32 cosAngle = cosf(angle);
    f32 scale;

    if (angle < mConstructorFrontAngle)
    {
        f32 right = mFrontXForm[0][0] * sinAngle + mFrontXForm[0][1] * cosAngle;
        f32 left = mFrontXForm[1][0] * sinAngle + mFrontXForm[1][1] * cosAngle;
        f32 center = 0.0f;
        if (mNumSpeakers == 5)
        {
            center = right < left ? right : left;
            center = mAttribute[ATTRIBUTE_SETCENTERLEVEL].f32 * center;
            right -= center;
            left -= center;
            center = mFrontProjection * center;
        }
        scale = pEmitter->dist / sqrtf(left * left + center * center + right * right);
        mLevel[emitter][FRONTRIGHT] += right * scale;
        mLevel[emitter][FRONTLEFT] += left * scale;
        mLevel[emitter][CENTER] += center * scale;
    }
    else if (angle < mConstructorRearAngle)
    {
        f32 front = mLeftXForm[0][0] * sinAngle + mLeftXForm[0][1] * cosAngle;
        f32 rear = mLeftXForm[1][0] * sinAngle + mLeftXForm[1][1] * cosAngle;
        scale = pEmitter->dist / sqrtf(front * front + rear * rear);
        mLevel[emitter][FRONTLEFT] += front * scale;
        mLevel[emitter][REARLEFT] += rear * scale;
    }
    else if (angle < 6.2831855f - mConstructorRearAngle)
    {
        f32 left = mRearXForm[0][0] * sinAngle + mRearXForm[0][1] * cosAngle;
        f32 right = mRearXForm[1][0] * sinAngle + mRearXForm[1][1] * cosAngle;
        scale = pEmitter->dist / sqrtf(left * left + right * right);
        mLevel[emitter][REARLEFT] += left * scale;
        mLevel[emitter][REARRIGHT] += right * scale;
    }
    else
    {
        f32 rear = mRightXForm[0][0] * sinAngle + mRightXForm[0][1] * cosAngle;
        f32 front = mRightXForm[1][0] * sinAngle + mRightXForm[1][1] * cosAngle;
        scale = pEmitter->dist / sqrtf(rear * rear + front * front);
        mLevel[emitter][REARRIGHT] += rear * scale;
        mLevel[emitter][FRONTRIGHT] += front * scale;
    }
}

// 0x82B991D8
void Pan2D1::ComputeLevels()
{
    f32 mainLevel = mAttribute[ATTRIBUTE_SETMAINLEVEL].f32;
    mLFELevel = mAttribute[ATTRIBUTE_SETLFELEVEL].f32;

    if (mNumSpeakers == 2)
    {
        for (int emitter = 0; emitter < mNumEmitters; emitter++)
        {
            const f32 left = (mEmitters[emitter].y + 1.0f) * 0.5f;
            mLevel[emitter][0] = left;
            mLevel[emitter][1] = 1.0f - left;
            f32 scale = 1.0f / sqrtf(left * left + mLevel[emitter][1] * mLevel[emitter][1]);
            scale = scale * mNormalizationFactor * mainLevel;
            mLevel[emitter][0] = scale * left;
            mLevel[emitter][1] *= scale;
        }
    }
    else
    {
        for (int emitter = 0; emitter < mNumEmitters; emitter++)
        {
            ComputeInteriorTerm(emitter);
            ComputePerimeterTerm(emitter);

            f32 scale = 1.0f / sqrtf(mLevel[emitter][REARLEFT] * mLevel[emitter][REARLEFT] +
                                     mLevel[emitter][REARRIGHT] * mLevel[emitter][REARRIGHT] +
                                     mLevel[emitter][FRONTRIGHT] * mLevel[emitter][FRONTRIGHT] +
                                     mLevel[emitter][FRONTLEFT] * mLevel[emitter][FRONTLEFT] +
                                     mLevel[emitter][CENTER] * mLevel[emitter][CENTER]);
            scale = scale * mNormalizationFactor * mainLevel;
            mLevel[emitter][FRONTLEFT] *= scale;
            mLevel[emitter][CENTER] *= scale;
            mLevel[emitter][FRONTRIGHT] *= scale;
            mLevel[emitter][REARLEFT] *= scale;
            mLevel[emitter][REARRIGHT] *= scale;
        }
    }
}

// 0x82B99340. The levels move over the first 64 samples (1/64 at 0x820ADC00).
void Pan2D1::RampPanOutput(SampleBuffer *pDstSampleBuffer, SampleBuffer *pSrcSampleBuffer,
                           f32 (*oldLevels)[MAX_PANNED], f32 oldLFELevel)
{
    f32 increments[MAX_PANNED][MAX_PANNED];
    int out_remap[MAX_PANNED];

    for (int emitter = 0; emitter < mNumEmitters; emitter++)
    {
        for (int speaker = 0; speaker < MAX_PANNED; speaker++)
            increments[emitter][speaker] =
                (mLevel[emitter][speaker] - oldLevels[emitter][speaker]) * (1.0f / 64.0f);
    }
    f32 lfeIncrement = (mLFELevel - oldLFELevel) * (1.0f / 64.0f);

    if (mNumSpeakers == 4)
    {
        out_remap[0] = FRONTLEFT;
        out_remap[1] = FRONTRIGHT;
        out_remap[2] = REARLEFT;
        out_remap[3] = REARRIGHT;
    }
    else
    {
        for (int i = 0; i < MAX_PANNED; i++)
            out_remap[i] = i;
    }

    f32 *pSrc = pSrcSampleBuffer->LockChannel(0);
    for (u32 speaker = 0; speaker < static_cast<u32>(mNumSpeakers); speaker++)
    {
        CopyWithGainRamp(pDstSampleBuffer->LockChannel(speaker), pSrc,
                         oldLevels[0][out_remap[speaker]], increments[0][out_remap[speaker]],
                         Mixer::KU_FRAME_SIZE);
    }
    for (u32 emitter = 1; emitter < static_cast<u32>(mNumEmitters); emitter++)
    {
        pSrc = pSrcSampleBuffer->LockChannel(emitter);
        for (u32 speaker = 0; speaker < static_cast<u32>(mNumSpeakers); speaker++)
        {
            MixWithGainRamp(pDstSampleBuffer->LockChannel(speaker), pSrc,
                            oldLevels[emitter][out_remap[speaker]],
                            increments[emitter][out_remap[speaker]], Mixer::KU_FRAME_SIZE);
        }
    }

    if (GetOutputChannels() == 6)
    {
        if (GetInputChannels() == 6)
        {
            CopyWithGainRamp(pDstSampleBuffer->LockChannel(5), pSrcSampleBuffer->LockChannel(5),
                             oldLFELevel, lfeIncrement, Mixer::KU_FRAME_SIZE);
        }
        else
        {
            f32 *pDst = pDstSampleBuffer->LockChannel(5);
            CopyWithGainRamp(pDst, pSrcSampleBuffer->LockChannel(0), oldLFELevel, lfeIncrement,
                             Mixer::KU_FRAME_SIZE);
            for (u32 emitter = 1; emitter < static_cast<u32>(mNumEmitters); emitter++)
            {
                MixWithGainRamp(pDst, pSrcSampleBuffer->LockChannel(emitter), oldLFELevel,
                                lfeIncrement, Mixer::KU_FRAME_SIZE);
            }
        }
    }
}

// 0x82B995C8
void Pan2D1::PanOutput(SampleBuffer *pDstSampleBuffer, SampleBuffer *pSrcSampleBuffer)
{
    int out_remap[MAX_PANNED];

    if (mNumSpeakers == 4)
    {
        out_remap[0] = FRONTLEFT;
        out_remap[1] = FRONTRIGHT;
        out_remap[2] = REARLEFT;
        out_remap[3] = REARRIGHT;
    }
    else
    {
        for (int i = 0; i < MAX_PANNED; i++)
            out_remap[i] = i;
    }

    f32 *pSrc = pSrcSampleBuffer->LockChannel(0);
    for (u32 speaker = 0; speaker < static_cast<u32>(mNumSpeakers); speaker++)
    {
        CopyWithGain(pDstSampleBuffer->LockChannel(speaker), pSrc, mLevel[0][out_remap[speaker]],
                     Mixer::KU_FRAME_SIZE);
    }
    for (u32 emitter = 1; emitter < static_cast<u32>(mNumEmitters); emitter++)
    {
        pSrc = pSrcSampleBuffer->LockChannel(emitter);
        for (u32 speaker = 0; speaker < static_cast<u32>(mNumSpeakers); speaker++)
        {
            MixWithGain(pDstSampleBuffer->LockChannel(speaker), pSrc,
                        mLevel[emitter][out_remap[speaker]], Mixer::KU_FRAME_SIZE);
        }
    }

    if (GetOutputChannels() == 6)
    {
        if (GetInputChannels() == 6)
        {
            CopyWithGain(pDstSampleBuffer->LockChannel(5), pSrcSampleBuffer->LockChannel(5), mLFELevel,
                         Mixer::KU_FRAME_SIZE);
        }
        else
        {
            f32 *pDst = pDstSampleBuffer->LockChannel(5);
            CopyWithGain(pDst, pSrcSampleBuffer->LockChannel(0), mLFELevel, Mixer::KU_FRAME_SIZE);
            for (u32 emitter = 1; emitter < static_cast<u32>(mNumEmitters); emitter++)
                MixWithGain(pDst, pSrcSampleBuffer->LockChannel(emitter), mLFELevel, Mixer::KU_FRAME_SIZE);
        }
    }
}

// 0x82B997C8. A changed attribute ramps from the old levels, unless the voice just started.
BufferStatus Pan2D1::Process(PlugIn *pPlugIn, Mixer *pMixer, bool discontinuity)
{
    Pan2D1 *pThis = static_cast<Pan2D1 *>(pPlugIn);
    SampleBuffer *pSrcSampleBuffer = pMixer->mpSrcBuffer;
    SampleBuffer *pDstSampleBuffer = pMixer->mpDstBuffer;
    f32 panAngle = pThis->mAttribute[ATTRIBUTE_SETPANANGLE].f32;
    f32 panDistance = pThis->mAttribute[ATTRIBUTE_SETPANDISTANCE].f32;
    f32 panSize = pThis->mAttribute[ATTRIBUTE_SETPANSIZE].f32;
    f32 panTwist = pThis->mAttribute[ATTRIBUTE_SETPANTWIST].f32;
    f32 centerLevel = pThis->mAttribute[ATTRIBUTE_SETCENTERLEVEL].f32;
    f32 mainLevel = pThis->mAttribute[ATTRIBUTE_SETMAINLEVEL].f32;
    f32 lfeLevel = pThis->mAttribute[ATTRIBUTE_SETLFELEVEL].f32;

    if (panAngle != pThis->mPreviousPanAngle || panDistance != pThis->mPreviousPanDistance ||
        panSize != pThis->mPreviousPanSize || panTwist != pThis->mPreviousPanTwist ||
        centerLevel != pThis->mPreviousCenterLevel || mainLevel != pThis->mPreviousMainLevel ||
        lfeLevel != pThis->mPreviousLfeLevel)
    {
        f32 oldLevels[MAX_PANNED][MAX_PANNED];
        f32 oldLFELevel = pThis->mLFELevel;
        for (int emitter = 0; emitter < pThis->mNumEmitters; emitter++)
        {
            for (int speaker = 0; speaker < MAX_PANNED; speaker++)
                oldLevels[emitter][speaker] = pThis->mLevel[emitter][speaker];
        }

        pThis->EmitterConfig();
        pThis->ComputeLevels();

        pThis->mPreviousPanAngle = panAngle;
        pThis->mPreviousPanDistance = panDistance;
        pThis->mPreviousPanSize = panSize;
        pThis->mPreviousPanTwist = panTwist;
        pThis->mPreviousCenterLevel = centerLevel;
        pThis->mPreviousMainLevel = mainLevel;
        pThis->mPreviousLfeLevel = lfeLevel;

        if (discontinuity)
            pThis->PanOutput(pDstSampleBuffer, pSrcSampleBuffer);
        else
            pThis->RampPanOutput(pDstSampleBuffer, pSrcSampleBuffer, oldLevels, oldLFELevel);
    }
    else
    {
        if (discontinuity)
        {
            pThis->EmitterConfig();
            pThis->ComputeLevels();
        }
        pThis->PanOutput(pDstSampleBuffer, pSrcSampleBuffer);
    }

    pMixer->SwapBuffers();
    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
