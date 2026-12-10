#include "SDKs/RenderEngineClub/MAIN/components/src/vertexbuffer.h"
#include <xtl.h>
#include "SDKs/RenderEngineClub/MAIN/components/src/texture.h"
// ============================================================================
// GameSource/Effects/Particles/Native/BrnSparkRenderer_Render.cpp
//
// The spark RENDER half:
//   SparkArray::CalculateSparkPosition            @0x8291FC78   (54 instr)
//   SparkArray::RenderBank                        @0x8291FD50   (1,033 instr)
//   SparkVertexBufferBuilder::BuildDispatchData   @0x82920D78   (101 instr)
//
// ================================ WHAT A SPARK IS, ON SCREEN ================================
// Not a billboard quad: a MOTION-BLURRED RIBBON. The particle module keeps a ring of up to
// eight camera snapshots (SparkFrameDataSet), and RenderBank evaluates the SAME spark at
// each of those snapshot times, transforms every sample into that snapshot's own view space,
// and stitches the samples into one triangle strip whose half-width is the spark's size times
// the array's mfSparkRadius. That is why the sparks off a scraping car read as streaks that
// bend with the camera rather than as dots.
//
// The whole geometry pipeline is the console's, in this order:
//   1. walk the frame ring while (frames[0].time - frames[i].time) < the blur window and the
//      timestamps still differ (max 8) -> luFrameCount, and record each frame's NORMALISED
//      age, which is the ribbon's u texture coordinate;
//   2. pack the four Vector4 colours into four D3D colour dwords, scaled by the white level
//      (x 255.9) and clamped;
//   3. build TWO view-projection matrices -- frames[0] and frames[luFrameCount-1] -- and use
//      them to frustum-cull each live spark by its newest and oldest sample (an index list);
//   4. for each surviving spark, evaluate CalculateSparkPosition at every ring frame,
//      transform into that frame's VIEW space, take a central-difference tangent, cross it
//      with the view-space position to get the ribbon's width direction, normalise, and emit
//      two vertices per sample.
//
// Everything below is store-for-store off that asm; the derivations are spelled at each step.
// ============================================================================

#include "GameSource/Effects/Particles/Native/BrnSparkRenderer.h"
#include "GameSource/Effects/Particles/Native/BrnNativeParticleVertex.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/Jobs/CgsJobAssertBuffer.h"   // CGS_JOB_ASSERT_LOG / CGS_JOB_ASSERT_BREAK
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include <cmath>
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm3d.h"                 // CgsGraphics::Im3d (Dispatch drives it)
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"           // ImRendererBase::mgpActiveRenderer
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasicColouredTexturedVertex.h"  // the 24-byte stride
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"              // shadow::Device
#include <cstring>   // memcpy -- the host-endian-explicit vertex colour word
// ---- the device surface SparkRenderer::Dispatch binds through -------------------------------
// The same minimal extern surface the Lion particle dispatch declares
// (SDKs/.../ParticleRender/ParticleRender.cpp) and the tyre-mark pass declares for its three
// state appliers (BrnTrailRender.cpp). No project TU homes the D3DDevice_* thunks; they match
// the XDK d3d9 fast-set API and the shadow-device precedent.
struct IDirect3DDevice9;
extern IDirect3DDevice9* gpD3DDevice;

// The job-side assertions of SparkArray::RenderBank (ARTIST 0x8291FD50) and
// SparkVertexBufferBuilder::BuildDispatchData (0x82920D78) run on the particle-render job, so ARTIST
// expands each as PrintStringed(file, 0, line, message) plus the MSR[SE] trap, twice (D13;
// CgsJobAssertBuffer.h), the same two-copy sequence as PolygonSoupTesterJob.cpp. Each site loads the
// file and message literals ARTIST shows, in the spelling it carries:
//   0x82101460  BrnSparkRenderer.h   (absolute, lowercase)   luFrameId < knSparksMaxBlurFrames   (h:134)
//   0x82010D58  FXBuckets.h          (relative)               h:116 / :133 luParticle, h:152 bucket count
//   0x82101508  BrnSparkRenderer.cpp (absolute, uppercase)    :745 RenderBank, :1236 BuildDispatchData
#define BRNSPARKRENDERER_H_FILE   "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\effects\\particles\\native\\BrnSparkRenderer.h"
#define FXBUCKETS_H_FILE          "..\\..\\..\\GameSource\\Effects/Particles/Native/FXBuckets.h"
#define BRNSPARKRENDERER_CPP_FILE "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameSource\\Effects\\Particles\\Native\\BrnSparkRenderer.cpp"
#define SPARK_JOB_ASSERT_FAIL(file, line, message)  \
    {                                               \
        CGS_JOB_ASSERT_LOG(file, line, message);    \
        CGS_JOB_ASSERT_BREAK();                     \
        CGS_JOB_ASSERT_LOG(file, line, message);    \
        CGS_JOB_ASSERT_BREAK();                     \
    }



namespace BrnParticle
{
namespace Native
{

namespace
{
    typedef rw::math::vpu::Vector4 Vector4;

    inline Vector4 VecSplat(f32 value) { return Vector4(value, value, value, value); }
    inline Vector4 VecAdd(const Vector4& a, const Vector4& b) { return Vector4(__vaddfp(a.mV, b.mV)); }
    inline Vector4 VecSub(const Vector4& a, const Vector4& b) { return Vector4(__vsubfp(a.mV, b.mV)); }
    inline Vector4 VecMul(const Vector4& a, const Vector4& b) { return Vector4(__vmulfp(a.mV, b.mV)); }
    inline Vector4 VecScale(const Vector4& a, f32 scale) { return VecMul(a, VecSplat(scale)); }
    inline Vector4 VecMulAdd(const Vector4& a, f32 scale, const Vector4& b)
    { return Vector4(__vmaddfp(a.mV, VecSplat(scale).mV, b.mV)); }

    // The console's row-vector transform: out = m.xAxis*v.x + m.yAxis*v.y + m.zAxis*v.z + m.wAxis
    // (four vmaddfp against splatted lanes, wAxis seeded first).
    inline Vector4 TransformPoint(const Vector4& lrRow0, const Vector4& lrRow1,
                                  const Vector4& lrRow2, const Vector4& lrRow3,
                                  const Vector4& lrPoint)
    {
        Vector4 lResult = lrRow3;
        lResult = VecMulAdd(lrRow0, lrPoint.GetX().GetFloat(), lResult);
        lResult = VecMulAdd(lrRow1, lrPoint.GetY().GetFloat(), lResult);
        lResult = VecMulAdd(lrRow2, lrPoint.GetZ().GetFloat(), lResult);
        return lResult;
    }

    // flt_82101590 -- the console's colour scale. 255.9, NOT 255: the fctidz truncation that
    // follows it rounds 1.0 down to 255 with a plain 255 multiplier, which is the standard
    // "just under 256" float->byte convention.
    const f32 KF_COLOUR_SCALE = 255.89999389648438f;

    // unk_8210145C -- FLT_EPSILON, the degenerate-tangent guard in the normalise step.
    const f32 KF_TANGENT_EPSILON = 1.1920928955078125e-07f;

    // The console's four-lane float->byte pack: fctidz per lane, then
    //   (alpha << 24) | (blue << 16) | (green << 8) | red
    // built by the `rotlwi 8 / or / slwi 8 / or / slwi 8 / or` chain at 0x8291FF7C..0x8291FFC4.
    inline u32 PackColour(const Vector4& lrColour)
    {
        const u32 luRed   = static_cast<u32>(static_cast<s64>(lrColour.GetX().GetFloat())) & 0xFFu;
        const u32 luGreen = static_cast<u32>(static_cast<s64>(lrColour.GetY().GetFloat())) & 0xFFu;
        const u32 luBlue  = static_cast<u32>(static_cast<s64>(lrColour.GetZ().GetFloat())) & 0xFFu;
        const u32 luAlpha = static_cast<u32>(static_cast<s64>(lrColour.GetW().GetFloat())) & 0xFFu;
        return (luAlpha << 24) | (luBlue << 16) | (luGreen << 8) | luRed;
    }

    // ⭐⭐⭐ THE VERTEX COLOUR WORD -- AND THE ENDIAN TRAP IN IT (corrected 2026-09-06).
    //
    // The console re-orders the packed word before handing it to NativeParticleVertex::
    // VertexIterator::Write (0x82920BAC..0x82920BF0), as six extract/insert steps:
    //   b0 = word >> 24 ; b1 = (word >> 16) & 0xFF ; b2 = (word >> 8) & 0xFF ; b3 = word & 0xFF
    //   r3  = b2 ; insrwi r3, b3, 8, 16   -> r3  = (b3 << 8) | b2
    //   r30 = b1 ; insrwi r30, r3, 24, 0  -> r30 = (r3 << 8) | b1
    //   r30 = (r30 << 8) | b0
    // i.e. a full byte REVERSAL of PackColour's (a<<24)|(b<<16)|(g<<8)|r.
    //
    // ⛔ REPRODUCING THAT REVERSAL AS AN ARITHMETIC OPERATION ON THE HOST IS WRONG, AND THE FIRST
    // COMMITTED VERSION OF THIS FUNCTION DID EXACTLY THAT. The reversal is an ENDIAN SWAP, not a
    // channel swizzle: what the element needs is a MEMORY IMAGE of R,G,B,A at increasing addresses,
    // because the declaration reads it as UBYTE4N (element word 0x014C86; see the derivation in
    // pc/gcm/renderengine/ImmediateMode.cpp:212).
    //     packed word (a<<24)|(b<<16)|(g<<8)|r
    //       on BIG-endian X360  -> memory [A][B][G][R]; the console's reversal makes it [R][G][B][A]
    //       on LITTLE-endian PC -> memory [R][G][B][A] ALREADY; re-applying the reversal makes it
    //                              [A][B][G][R], and the shader reads (x,y,z,w) = (a,b,g,r).
    // With the instrument's forced colour the difference is not subtle: the ribbon witness printed
    // colour=FFE1ADFF, whose little-endian memory image is [FF][AD][E1][FF] -- a pale CYAN --
    // where the intended channels are r=FF g=E1 b=AD, a warm orange-white.
    //
    // This is the SAME correction renderengine::CoronaBuffer::Iterator::Write @0x823F3350 carries
    // in its own banner (SDKs/RenderEngineClub/.../rwgcoronabufferiterator.cpp:29-44), for the same
    // element word, and it is written the same way here: BYTE BY BYTE, so the stored order is
    // R,G,B,A on any host and the question cannot come back.
    inline u32 VertexColourWordRGBA(u32 luPackedColour)
    {
        u8 lau8Channels[4];
        lau8Channels[0] = static_cast<u8>( luPackedColour        & 0xFFu);   // R
        lau8Channels[1] = static_cast<u8>((luPackedColour >>  8) & 0xFFu);   // G
        lau8Channels[2] = static_cast<u8>((luPackedColour >> 16) & 0xFFu);   // B
        lau8Channels[3] = static_cast<u8>((luPackedColour >> 24) & 0xFFu);   // A

        u32 luWord = 0;
        std::memcpy(&luWord, lau8Channels, sizeof(luWord));
        return luWord;
    }

    // One ribbon sample: the console's 0x30-byte stack record (var_720, stride 0x30).
    struct SparkRibbonPoint
    {
        Vector4 mViewPosition;   // +0x00
        Vector4 mTangent;        // +0x10 (a central difference, then normalise(p x t))
        f32     mfAge;           // +0x20
        f32     maPad[3];
    };
}

// =============================================================================================
// SparkArray::CalculateSparkPosition @0x8291FC78 -- a pure-VMX leaf, no branches, no calls.
//
// The spark's velocity is scaled by a value that ramps linearly from mfDragInitialVelocityScale
// to mfDragTerminalVelocityScale over mfDragDuration and then holds. Integrating that ramp
// gives the displacement factor the console evaluates here, spelled with min/max so both
// phases are one expression:
//
//     lo = min(t, dur) ; hi = max(t, dur)
//     s  = lo*init + hi*term + lo*lo*(term-init)/(2*dur) - dur*term
//     p  = position + velocity*s + halfGravity*t*t
//
// Check it against SpawnSpark's own model: s(0) == 0 (0 + dur*term + 0 - dur*term) and
// s(dur) == dur*(init+term)/2, the average of the ramp. lDragParams is the vector
// (init, term, (term-init)/(2*dur), dur*term) RenderBank builds once per bank.
//
// ⭐ THE LAST TWO INSTRUCTIONS ARE THE BOUNCE. The tail compares splat(p.y) with splat(p.w)
// and vperms the larger into lane 1 through [unk_8327F140 + 0x40 + srcword*0x10] -- the
// engine lane-insert table's LANE 1 row, source word 1 when y wins and 3 when w does. Because
// halfGravity is (0, g/2, 0, g/2) and mVelocity.w is the post-bounce vertical velocity
// SpawnSpark solved, the w lane is a SECOND ballistic track: the spark that has already
// bounced. Taking the max is what makes the spark skip off the ground instead of sinking
// through it. This is the independent confirmation that SpawnSpark's w lanes were read right.
// =============================================================================================
rw::math::vpu::Vector4 SparkArray::CalculateSparkPosition(
    rw::math::vpu::Vector4::InParam lPosition,
    rw::math::vpu::Vector4::InParam lVelocity,
    rw::math::vpu::Vector4::InParam lAge,
    rw::math::vpu::Vector4::InParam lHalfGravity,
    rw::math::vpu::Vector4::InParam lDragDuration,
    rw::math::vpu::Vector4::InParam lDragParams)
{
    // vmaxfp / vminfp, per lane.
    Vector4 lHi(__vmaxfp(lAge.mV, lDragDuration.mV));
    Vector4 lLo(__vminfp(lAge.mV, lDragDuration.mV));

    const Vector4 lInitial  = VecSplat(lDragParams.GetX().GetFloat());
    const Vector4 lTerminal = VecSplat(lDragParams.GetY().GetFloat());
    const Vector4 lHalfSlope= VecSplat(lDragParams.GetZ().GetFloat());
    const Vector4 lRampArea = VecSplat(lDragParams.GetW().GetFloat());

    const Vector4 lAgeSquared = VecMul(lAge, lAge);
    const Vector4 lLoSquared  = VecMul(lLo, lLo);

    Vector4 lScale(__vmaddfp(lLo.mV, lInitial.mV, VecMul(lHi, lTerminal).mV));
    lScale = Vector4(__vmaddfp(lLoSquared.mV, lHalfSlope.mV, lScale.mV));
    lScale = VecSub(lScale, lRampArea);

    Vector4 lResult(__vmaddfp(lVelocity.mV, lScale.mV, lPosition.mV));
    lResult = Vector4(__vmaddfp(lHalfGravity.mV, lAgeSquared.mV, lResult.mV));

    // The lane-1 insert: y := max(y, w) -- the un-bounced and bounced tracks.
    if (!(lResult.GetY().GetFloat() > lResult.GetW().GetFloat()))
        lResult.SetY(lResult.GetW());

    return lResult;
}

// =============================================================================================
// SparkArray::RenderBank @0x8291FD50.
//
// Register contract, taken from BuildDispatchData's own call setup (0x82920E40..0x82920E84):
//   r3 this  r4 the vertex iterator  r5 the locked buffer  r6 the batch  r7 the bank
//   r8 <eaten by f1>  r9 the frame-data set    f1 mfSparkRadius  f2 the blur window
//   f3 the white level
// r5 and r6 are never read by the body -- the batch's vertex count is filled by EndBatch, not
// here -- but they are the console's parameters and are spelled as such.
// =============================================================================================
void SparkArray::RenderBank(NativeParticleVertex::VertexIterator& lrIterator,
                            EffectsVertexBufferLocked*            lpLockedBuffer,
                            SparkBatch*                           lpBatch,
                            const SparkBank&                      lrBank,
                            f32                                   lfSparkRadius,
                            const SparkFrameDataSet&              lrFrameData,
                            f32                                   lfMotionBlurWindow,
                            f32                                   lfWhiteLevel) const
{
    (void)lpLockedBuffer;   // r5 -- passed, never read by the X360 body
    (void)lpBatch;          // r6 -- likewise

    // `lwz r11, 0(r24) ; cmplwi ; beq -> exit`: an empty bank draws nothing.
    if (lrBank.mpBuckets == 0)
        return;

    // ---- 1. the motion-blur frame window ----------------------------------------------------
    // The gravity vector every CalculateSparkPosition call is handed: (0, g/2, 0, g/2). The
    // duplicated w lane is what makes the bounce track fall at the same rate as the direct one.
    const f32     lfHalfGravity  = mfGravityStrength * 0.5f;
    const Vector4 lHalfGravityVec( 0.0f, lfHalfGravity, 0.0f, lfHalfGravity );

    const f32 lfNewestTime = lrFrameData.GetFrame(0).mfTimeStamp;

    u32 luLastFrame = 0;
    while (true)
    {
        if ((lfNewestTime - lrFrameData.GetFrame(luLastFrame).mfTimeStamp) >= lfMotionBlurWindow)
            break;
        // Two identical timestamps mean the ring has not been advanced that far yet.
        if (lrFrameData.GetFrame(luLastFrame).mfTimeStamp
            == lrFrameData.GetFrame(luLastFrame + 1).mfTimeStamp)
            break;
        ++luLastFrame;
        if (luLastFrame >= 7)
            break;
    }
    if (luLastFrame == 0)
        return;

    const u32 luFrameCount = luLastFrame + 1;

    // The per-frame u texture coordinate: age / window, so the ribbon's texture runs from the
    // head (0) to the tail (1).
    const f32 lfInverseWindow = 1.0f / lfMotionBlurWindow;
    f32 lafFrameU[knSparksMaxBlurFrames];
    for (u32 luFrame = 0; luFrame < luFrameCount; ++luFrame)
    {
        if (!(luFrame < knSparksMaxBlurFrames))   // ARTIST 0x8291FE84 / 0x8291FEAC
            SPARK_JOB_ASSERT_FAIL(BRNSPARKRENDERER_H_FILE, 134, "luFrameId < knSparksMaxBlurFrames");
        lafFrameU[luFrame] =
            (lfNewestTime - lrFrameData.GetFrame(luFrame).mfTimeStamp) * lfInverseWindow;
    }

    // ---- 2. the four packed colours ---------------------------------------------------------
    // colour * (wl*255.9, wl*255.9, wl*255.9, 255.9), clamped to (255.9, 255.9, 255.9, 255.9)
    // -- the alpha lane is NOT scaled by the white level, only the three colour lanes are.
    const f32     lfWhiteScale = lfWhiteLevel * KF_COLOUR_SCALE;
    const Vector4 lColourScale( lfWhiteScale, lfWhiteScale, lfWhiteScale, KF_COLOUR_SCALE );
    const Vector4 lColourCeil(KF_COLOUR_SCALE, KF_COLOUR_SCALE, KF_COLOUR_SCALE, KF_COLOUR_SCALE);

    f32 lafLifetimes[4];
    u32 lauPackedColours[4];
    for (u32 luColour = 0; luColour < 4; ++luColour)
    {
        Vector4 lScaled = VecMul(maColours[luColour], lColourScale);
        lScaled = Vector4(__vminfp(lScaled.mV, lColourCeil.mV));
        lauPackedColours[luColour] = PackColour(lScaled);
        lafLifetimes[luColour]     = mafLifetimes[luColour];   // the stack copy at var_7D0
    }

    // ---- 3. the drag-parameter vector, built once ------------------------------------------
    const Vector4 lDragParams( mfDragInitialVelocityScale,
                                  mfDragTerminalVelocityScale,
                                  (mfDragTerminalVelocityScale - mfDragInitialVelocityScale)
                                      / (mfDragDuration * 2.0f),
                                  mfDragDuration * mfDragTerminalVelocityScale );
    const Vector4 lDragDurationVec = VecSplat(mfDragDuration);

    // The two ages the cull pass evaluates at: the newest frame and frames[luLastFrame - 1].
    // (The console really does use luLastFrame - 1 here and 0..luLastFrame in the vertex pass;
    // reproduced, not tidied.)
    if (!((luLastFrame - 1) < knSparksMaxBlurFrames))   // ARTIST 0x8292003C / 0x82920064
        SPARK_JOB_ASSERT_FAIL(BRNSPARKRENDERER_H_FILE, 134, "luFrameId < knSparksMaxBlurFrames");
    const f32 lfOldestCullTime = lrFrameData.GetFrame(luLastFrame - 1).mfTimeStamp;

    // ---- 4. the two view-projection matrices used for culling -------------------------------
    // A Matrix44Affine's rows carry no w, so the console vrlimi's 0 into rows 0..2 and 1 into
    // row 3 before concatenating with the projection.
    const SparkFrameData& lrNewestFrame = lrFrameData.GetFrame(0);
    if (!((luLastFrame - 1) < knSparksMaxBlurFrames))   // ARTIST 0x829200CC / 0x829200F4
        SPARK_JOB_ASSERT_FAIL(BRNSPARKRENDERER_H_FILE, 134, "luFrameId < knSparksMaxBlurFrames");
    const SparkFrameData& lrOldestFrame = lrFrameData.GetFrame(luLastFrame - 1);

    Vector4 laCullMatrixA[4];
    Vector4 laCullMatrixB[4];
    {
        const rw::math::vpu::Matrix44& lrProjection = lrNewestFrame.mProjectionMatrix;

        const Vector4 laViewA[4] = {
            Vector4(lrNewestFrame.mViewMatrix.xAxis, 0.0f),
            Vector4(lrNewestFrame.mViewMatrix.yAxis, 0.0f),
            Vector4(lrNewestFrame.mViewMatrix.zAxis, 0.0f),
            Vector4(lrNewestFrame.mViewMatrix.wAxis, 1.0f),
        };
        const Vector4 laViewB[4] = {
            Vector4(lrOldestFrame.mViewMatrix.xAxis, 0.0f),
            Vector4(lrOldestFrame.mViewMatrix.yAxis, 0.0f),
            Vector4(lrOldestFrame.mViewMatrix.zAxis, 0.0f),
            Vector4(lrOldestFrame.mViewMatrix.wAxis, 1.0f),
        };

        for (u32 luRow = 0; luRow < 4; ++luRow)
        {
            laCullMatrixA[luRow] = VecMulAdd(lrProjection.wAxis, laViewA[luRow].GetW().GetFloat(),
                                   VecMulAdd(lrProjection.zAxis, laViewA[luRow].GetZ().GetFloat(),
                                   VecMulAdd(lrProjection.yAxis, laViewA[luRow].GetY().GetFloat(),
                                             VecScale(lrProjection.xAxis, laViewA[luRow].GetX().GetFloat()))));
            laCullMatrixB[luRow] = VecMulAdd(lrProjection.wAxis, laViewB[luRow].GetW().GetFloat(),
                                   VecMulAdd(lrProjection.zAxis, laViewB[luRow].GetZ().GetFloat(),
                                   VecMulAdd(lrProjection.yAxis, laViewB[luRow].GetY().GetFloat(),
                                             VecScale(lrProjection.xAxis, laViewB[luRow].GetX().GetFloat()))));
        }
    }

    // ---- 5. per bucket ----------------------------------------------------------------------
    for (const SparkBucket* lpBucket = lrBank.mpBuckets;
         lpBucket != 0;
         lpBucket = static_cast<const SparkBucket*>(lpBucket->mpNextBucket))
    {
        // ---- 5a. cull, into an index list --------------------------------------------------
        u32 lauVisible[SparkBucket::KuMaxNumParticles];
        u32 luVisibleCount = 0;

        for (u32 luParticle = 0;
             luParticle < lpBucket->mu16NumberOfParticlesInBucket;
             ++luParticle)
        {
            if (!(lpBucket->mu16NumberOfParticlesInBucket <= SparkBucket::KuMaxNumParticles))   // ARTIST 0x82920340 / 0x82920368
                SPARK_JOB_ASSERT_FAIL(FXBUCKETS_H_FILE, 152, "mu16NumberOfParticlesInBucket <= KuMaxNumParticles");
            const u32 luIndex = luParticle & 0xFFu;
            if (!(luIndex < SparkBucket::KuMaxNumParticles))   // ARTIST 0x829203AC / 0x829203D4
                SPARK_JOB_ASSERT_FAIL(FXBUCKETS_H_FILE, 116, "luParticle < KuMaxNumParticles");

            const f32 lfBirthTime = lpBucket->maParticleBirthTimes[luIndex];
            // Not born yet in this ring's newest frame.
            if (lfBirthTime > lfNewestTime)
                continue;
            // Dead, with the whole blur window already past it.
            if ((lafLifetimes[luParticle & 3] + lfBirthTime + lfMotionBlurWindow) <= lfNewestTime)
                continue;

            if (!(luIndex < SparkBucket::KuMaxNumParticles))   // ARTIST 0x82920448 / 0x82920470
                SPARK_JOB_ASSERT_FAIL(FXBUCKETS_H_FILE, 133, "luParticle < KuMaxNumParticles");
            const BrnSpark& lrSpark = lpBucket->maParticleData[luIndex];

            const Vector4 lNewest = CalculateSparkPosition(
                lrSpark.mPosition, lrSpark.mVelocity, VecSplat(lfNewestTime - lfBirthTime),
                lHalfGravityVec, lDragDurationVec, lDragParams);
            const Vector4 lOldest = CalculateSparkPosition(
                lrSpark.mPosition, lrSpark.mVelocity, VecSplat(lfOldestCullTime - lfBirthTime),
                lHalfGravityVec, lDragDurationVec, lDragParams);

            const Vector4 lClipA = TransformPoint(laCullMatrixA[0], laCullMatrixA[1],
                                                  laCullMatrixA[2], laCullMatrixA[3], lNewest);
            const Vector4 lClipB = TransformPoint(laCullMatrixB[0], laCullMatrixB[1],
                                                  laCullMatrixB[2], laCullMatrixB[3], lOldest);

            // Six frustum tests, each "reject only if BOTH ends fail": behind the camera,
            // left of -w, right of +w, below -w, above +w. The console spells each pair as
            // vcmpgtfp./vcmpgefp. on splatted lanes with the sign flipped by vxor against
            // 0x80000000 (`vslw v9, -1, -1`).
            if (!(lClipA.GetW().GetFloat() > 0.0f) && !(lClipB.GetW().GetFloat() > 0.0f))
                continue;
            if (!(lClipA.GetX().GetFloat() >= -lClipA.GetW().GetFloat()) && !(lClipB.GetX().GetFloat() >= -lClipB.GetW().GetFloat()))
                continue;
            if (!(lClipA.GetW().GetFloat() >= lClipA.GetX().GetFloat()) && !(lClipB.GetW().GetFloat() >= lClipB.GetX().GetFloat()))
                continue;
            if (!(lClipA.GetY().GetFloat() >= -lClipA.GetW().GetFloat()) && !(lClipB.GetY().GetFloat() >= -lClipB.GetW().GetFloat()))
                continue;
            if (!(lClipA.GetW().GetFloat() >= lClipA.GetY().GetFloat()) && !(lClipB.GetW().GetFloat() >= lClipB.GetY().GetFloat()))
                continue;

            if (!(luVisibleCount < SparkBucket::KuMaxNumParticles))   // ARTIST 0x8292069C / 0x829206C4
                SPARK_JOB_ASSERT_FAIL(BRNSPARKRENDERER_CPP_FILE, 745, "luNumSparksToRender < KU_SPARK_BUCKET_SIZE");
            lauVisible[luVisibleCount] = luParticle;
            ++luVisibleCount;
        }

        // ---- 5b. is there room? --------------------------------------------------------------
        // (luFrameCount + 1) * visible * 2 vertices; the console bails out of the WHOLE bank,
        // not just this bucket, and says so on the debug print stream.
        const u32 luVerticesFree   = lrIterator.GetVerticesFree();
        const u32 luVerticesNeeded = (luFrameCount + 1) * luVisibleCount * 2;
        if (luVerticesFree < luVerticesNeeded)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                *CgsDev::Log::gpDebugPrint << "Sparks: Particle vertex buffer full.";
            return;
        }
        if (luVisibleCount == 0)
            continue;

        // ---- 5c. per visible spark: build and emit the ribbon --------------------------------
        for (u32 luVisible = 0; luVisible < luVisibleCount; ++luVisible)
        {
            const u32 luParticle = lauVisible[luVisible];
            const u32 luIndex    = luParticle & 0xFFu;
            if (!(luIndex < SparkBucket::KuMaxNumParticles))   // ARTIST 0x82920750 / 0x82920778
                SPARK_JOB_ASSERT_FAIL(FXBUCKETS_H_FILE, 116, "luParticle < KuMaxNumParticles");

            const f32 lfLifetime  = lafLifetimes[luParticle & 3];
            const f32 lfBirthTime = lpBucket->maParticleBirthTimes[luIndex];

            if (!(luIndex < SparkBucket::KuMaxNumParticles))   // ARTIST 0x829207C4 / 0x829207EC
                SPARK_JOB_ASSERT_FAIL(FXBUCKETS_H_FILE, 133, "luParticle < KuMaxNumParticles");
            const BrnSpark& lrSpark = lpBucket->maParticleData[luIndex];

            // (i) one sample per ring frame, in THAT frame's view space.
            SparkRibbonPoint laPoints[knSparksMaxBlurFrames];
            for (u32 luFrame = 0; luFrame < luFrameCount; ++luFrame)
            {
                if (!(luFrame < knSparksMaxBlurFrames))   // ARTIST 0x82920854 / 0x8292087C
                    SPARK_JOB_ASSERT_FAIL(BRNSPARKRENDERER_H_FILE, 134, "luFrameId < knSparksMaxBlurFrames");
                const SparkFrameData& lrFrame = lrFrameData.GetFrame(luFrame);
                const f32 lfAge = lrFrame.mfTimeStamp - lfBirthTime;
                laPoints[luFrame].mfAge = lfAge;

                if (!(luFrame < knSparksMaxBlurFrames))   // ARTIST 0x829208E4 / 0x8292090C
                    SPARK_JOB_ASSERT_FAIL(BRNSPARKRENDERER_H_FILE, 134, "luFrameId < knSparksMaxBlurFrames");
                const Vector4 lWorld = CalculateSparkPosition(
                    lrSpark.mPosition, lrSpark.mVelocity, VecSplat(lfAge),
                    lHalfGravityVec, lDragDurationVec, lDragParams);

                const rw::math::vpu::Matrix44Affine& lrView = lrFrame.mViewMatrix;
                const Vector4 laViewRows[4] = {
                    Vector4(lrView.xAxis.mV),
                    Vector4(lrView.yAxis.mV),
                    Vector4(lrView.zAxis.mV),
                    Vector4(lrView.wAxis.mV),
                };
                laPoints[luFrame].mViewPosition = TransformPoint(
                    laViewRows[0], laViewRows[1], laViewRows[2], laViewRows[3], lWorld);
            }

            // (ii) the streak direction: a central difference along the ring, forward at the
            // head and backward at the tail.
            laPoints[0].mTangent = VecSub(laPoints[1].mViewPosition, laPoints[0].mViewPosition);
            for (u32 luFrame = 1; luFrame + 1 < luFrameCount; ++luFrame)
            {
                laPoints[luFrame].mTangent = VecSub(laPoints[luFrame + 1].mViewPosition,
                                                    laPoints[luFrame - 1].mViewPosition);
            }
            laPoints[luFrameCount - 1].mTangent =
                VecSub(laPoints[luFrameCount - 1].mViewPosition,
                       laPoints[luFrameCount - 2].mViewPosition);

            // (iii) the ribbon's width direction: normalize(viewPosition x tangent). The
            // console builds the cross product with two vpermwi128 0x63 word rotations
            // (y,z,x,w) and one vnmsubfp, then normalises with vrsqrtefp plus TWO
            // Newton-Raphson refinements. A tangent whose cross product is entirely under
            // FLT_EPSILON is left alone (degenerate: the spark has not moved).
            for (u32 luFrame = 0; luFrame < luFrameCount; ++luFrame)
            {
                const Vector4& lrP = laPoints[luFrame].mViewPosition;
                const Vector4& lrT = laPoints[luFrame].mTangent;
                Vector4 lCross( lrP.GetY().GetFloat() * lrT.GetZ().GetFloat() - lrP.GetZ().GetFloat() * lrT.GetY().GetFloat(),
                                   lrP.GetZ().GetFloat() * lrT.GetX().GetFloat() - lrP.GetX().GetFloat() * lrT.GetZ().GetFloat(),
                                   lrP.GetX().GetFloat() * lrT.GetY().GetFloat() - lrP.GetY().GetFloat() * lrT.GetX().GetFloat(),
                                   0.0f);
                const f32 lfLenSquared = lCross.GetX().GetFloat() * lCross.GetX().GetFloat() + lCross.GetY().GetFloat() * lCross.GetY().GetFloat()
                                       + lCross.GetZ().GetFloat() * lCross.GetZ().GetFloat();
                if (std::fabs(lCross.GetX().GetFloat()) > KF_TANGENT_EPSILON
                    || std::fabs(lCross.GetY().GetFloat()) > KF_TANGENT_EPSILON
                    || std::fabs(lCross.GetZ().GetFloat()) > KF_TANGENT_EPSILON)
                {
                    if (lfLenSquared > 0.0f)
                        laPoints[luFrame].mTangent = VecScale(lCross, 1.0f / std::sqrt(lfLenSquared));
                }
            }

            // (iv) the two ribbon edges, for every sample still inside the spark's lifetime.
            const f32 lfHalfWidth = lrSpark.mfSize * lfSparkRadius;
            Vector4 laEdgeA[knSparksMaxBlurFrames + 1];
            Vector4 laEdgeB[knSparksMaxBlurFrames + 1];
            f32     lafEdgeU[knSparksMaxBlurFrames + 1];
            u32     luEdgeCount = 0;
            for (u32 luFrame = 0; luFrame < luFrameCount; ++luFrame)
            {
                const f32 lfAge = laPoints[luFrame].mfAge;
                if (lfAge >= lfLifetime)
                    continue;
                if (lfAge <= 0.0f)
                    continue;

                const Vector4 lOffset = VecScale(laPoints[luFrame].mTangent, lfHalfWidth);
                laEdgeA[luEdgeCount]  = VecAdd(laPoints[luFrame].mViewPosition, lOffset);
                laEdgeB[luEdgeCount]  = VecSub(laPoints[luFrame].mViewPosition, lOffset);
                lafEdgeU[luEdgeCount] = lafFrameU[luFrame];
                ++luEdgeCount;
            }
            if (luEdgeCount < 2)
                continue;

            // (v) the tail is CLIPPED back to u == 1: the last pair is lerped between the last
            // two samples so the ribbon ends exactly at the blur window rather than past it.
            const u32 luLast = luEdgeCount - 1;
            const f32 lfULast = (lafEdgeU[luLast] > 1.0f) ? 1.0f : lafEdgeU[luLast];
            {
                const f32 lfUPrev = lafEdgeU[luLast - 1];
                f32 lfT = (1.0f - lfUPrev) / (lafEdgeU[luLast] - lfUPrev);
                if (lfT > 1.0f)
                    lfT = 1.0f;
                laEdgeA[luLast] = VecAdd(VecScale(VecSub(laEdgeA[luLast], laEdgeA[luLast - 1]), lfT),
                                         laEdgeA[luLast - 1]);
                laEdgeB[luLast] = VecAdd(VecScale(VecSub(laEdgeB[luLast], laEdgeB[luLast - 1]), lfT),
                                         laEdgeB[luLast - 1]);
                lafEdgeU[luLast] = lfULast;
            }

            // (vi) emit. The strip opens with a duplicate of edge A's first vertex and closes
            // with a duplicate of edge B's last, so consecutive sparks in the same batch are
            // joined by degenerate triangles.
            const u32 luColourWord = VertexColourWordRGBA(lauPackedColours[luParticle & 3]);
            f32 lafUv[2];

            lafUv[0] = lafEdgeU[0];
            lafUv[1] = 0.0f;
            lrIterator.Write(laEdgeA[0], reinterpret_cast<const int*>(&luColourWord), lafUv);

            for (u32 luEdge = 0; luEdge < luEdgeCount; ++luEdge)
            {
                lafUv[0] = lafEdgeU[luEdge];
                lafUv[1] = 0.0f;
                lrIterator.Write(laEdgeA[luEdge], reinterpret_cast<const int*>(&luColourWord), lafUv);
                lafUv[1] = 1.0f;
                lrIterator.Write(laEdgeB[luEdge], reinterpret_cast<const int*>(&luColourWord), lafUv);
            }

            lafUv[0] = lafEdgeU[luLast];
            lafUv[1] = 1.0f;
            lrIterator.Write(laEdgeB[luLast], reinterpret_cast<const int*>(&luColourWord), lafUv);
        }
    }
}

// =============================================================================================
// SparkVertexBufferBuilder::BuildDispatchData @0x82920D78.
//
// One batch per spark array. The regular bank always renders; the crash bank renders into the
// SAME batch when the caller asks for it, so a crash spark and an ordinary spark of the same
// array share one draw and one texture.
//
// lfMotionBlurScale is the caller's quality dial: the window handed to RenderBank is
// mfMotionBlurTime * (scale * 0.875 + 0.125) (`fmadds f29, f31, flt_8200D534, flt_82101594`),
// i.e. between an eighth and the whole of the array's authored blur time.
// =============================================================================================
void SparkVertexBufferBuilder::BuildDispatchData(EffectsVertexBufferLocked* lpLockedBuffer,
                                                 SparkBatchArray&           lrBatches,
                                                 SparkArray*                lpSparkArrays,
                                                 u32                        luNumSparkArrays,
                                                 f32                        lfMotionBlurScale,
                                                 const SparkFrameDataSet&   lrFrameData,
                                                 f32                        lfWhiteLevel,
                                                 bool                       lbRenderCrashBanks)
{
    if (!(luNumSparkArrays == eSparkArray_Max))   // ARTIST 0x82920DD8 / 0x82920E00
        SPARK_JOB_ASSERT_FAIL(BRNSPARKRENDERER_CPP_FILE, 1236, "luNumSparkArrays == eSparkArray_Max");

    const f32 lfBlurFraction = (lfMotionBlurScale * 0.875f) + 0.125f;

    for (u32 luArray = 0; luArray < luNumSparkArrays; ++luArray)
    {
        SparkArray& lrArray = lpSparkArrays[luArray];

        NativeParticleVertex::VertexIterator lIterator;
        SparkBatch                           lBatch;
        lpLockedBuffer->BeginBatch(lIterator, lBatch, NativeParticleVertex::GetStride());

        const f32 lfBlurWindow = lrArray.mfMotionBlurTime * lfBlurFraction;

        lrArray.RenderBank(lIterator, lpLockedBuffer, &lBatch, lrArray.mRegularBank,
                           lrArray.mfSparkRadius, lrFrameData, lfBlurWindow, lfWhiteLevel);
        if (lbRenderCrashBanks)
        {
            lrArray.RenderBank(lIterator, lpLockedBuffer, &lBatch, lrArray.mCrashBank,
                               lrArray.mfSparkRadius, lrFrameData, lfBlurWindow, lfWhiteLevel);
        }

        lpLockedBuffer->EndBatch(lIterator, lBatch, NativeParticleVertex::GetStride());

        if (lBatch.muVertexCount != 0)
        {
            lBatch.meArrayId = static_cast<ESparkArrayID>(luArray);
            lrBatches.Append(lBatch);
        }
    }
}

// ===============================================================================================
// SparkRenderer::Dispatch  @0x8228BBC8  (DWARF BrnSparkRenderer.cpp:1151; locals lStateLibrary :1166,
// lDrawParams :1172, lpVertexDescriptor :1182, luCount :1194, lBatch :1196, lpTexture :1201)
//
// The DEVICE half of the spark pass: replay the frame batch list that
// SparkVertexBufferBuilder::BuildDispatchData filled, one draw per batch.
//   - GetLength() inlined (CgsArray.h:336 tripwire, 0x8228BC00) and the empty list returns;
//   - ResetShadowing, then the state library's blend / rasteriser / depth-stencil states through the out-of-line
//     shadow::Device::SetState overloads (0x82276A68 / 0x82276B38 / 0x82276AD0) and its sampler (+0x40) through the
//     header-inline SetState(const SamplerState*, 0) (shadowingdevice.h:487, ApplyNativeSamplerState 0x827E8950);
//   - BeginRendering, SetTransform, then the vertex descriptor NativeParticleVertex::mpVertexDescriptor
//     (0x82FAB6A4) through the header-inline SetVertexDescriptor and the two D3DDevice_SetStreamSource calls (the
//     second carries the stride read from the descriptor's own table, as BrnSkyDomeManager's streams do);
//   - per batch: the vertex-count tripwire (BrnSparkRenderer.cpp:1193 in the unity), SparkArray::GetTexture's own
//     bounds tripwire (BrnSparkRenderer.h:240, header-inline), SetResource(texture, 0) (shadowingdevice.h:512,
//     header-inline), FlushVertexProgramState and the triangle-strip draw;
//   - ImRenderer<>::EndRendering inlined (CgsImRenderer.h:645).
// ===============================================================================================
#define CGS_ARTIST_UNITY_BRNSPARKRENDERER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Particles/Native/BrnSparkRenderer.cpp"
void SparkRenderer::Dispatch(rw::math::vpu::Matrix44::InParam lProjectionMatrix,
                             renderengine::VertexBuffer* lpVertexBuffer,
                             const SparkBatchArray& lBatchArray)
{
    if (lBatchArray.GetLength() != 0)
    {
        renderengine::DrawParameters lDrawParams;
        lDrawParams.SetPrimitiveType(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLESTRIP));   // X360 `li r4, 6`

        shadow::Device::ResetShadowing();

        const CgsGraphics::ImRendererBase::StateLibrary& lStateLibrary = CgsGraphics::ImRendererBase::GetStateLibrary();
        shadow::Device::SetState(lStateLibrary.mpBlendState_Additive);
        shadow::Device::SetState(lStateLibrary.mpRasterizerState_CullNone);
        shadow::Device::SetState(lStateLibrary.mpDepthStencilState_ZBufferOnWriteOff);
        shadow::Device::SetState(lStateLibrary.mpSamplerState_Linear_MipNearest_ClampUV, 0);

        mpRenderer->BeginRendering();
        mpRenderer->SetTransform(lProjectionMatrix);

        renderengine::VertexDescriptorData* const lpVertexDescriptor = NativeParticleVertex::GetVertexDescriptor();
        shadow::Device::SetVertexDescriptor(lpVertexDescriptor);
        D3DDevice_SetStreamSource(gpD3DDevice, 0, static_cast<D3DVertexBuffer*>(lpVertexBuffer), 0, 0, 1);
        D3DDevice_SetStreamSource(gpD3DDevice, 0, static_cast<D3DVertexBuffer*>(lpVertexBuffer), 0,
                                  lpVertexDescriptor->GetElementStrides()[0], 1);

        for (u32 luCount = 0; luCount < lBatchArray.GetLength(); ++luCount)
        {
            const SparkBatch& lBatch = lBatchArray[luCount];
            CGS_ASSERT_AT(lBatch.GetVertexCount() > 0, "lBatch.GetVertexCount() > 0",
                          CGS_ARTIST_UNITY_BRNSPARKRENDERER_CPP_FILE, 1193);

            renderengine::Texture* const lpTexture = SparkArray::GetTexture(lBatch.meArrayId);
            shadow::Device::SetResource(lpTexture, 0);

            lDrawParams.SetStartVertex(lBatch.GetStartVertex());
            lDrawParams.SetVertexCount(lBatch.GetVertexCount());
            shadow::Device::Draw(lDrawParams);
        }

        mpRenderer->EndRendering();
    }
}

} // namespace Native
} // namespace BrnParticle
