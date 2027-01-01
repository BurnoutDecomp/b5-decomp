// ============================================================================
// GameSource/Effects/Particles/Native/BrnSparkRenderer.cpp
//
// BrnParticle::Native::SparkArray / SparkArray::SparkBank / SparkRenderer --
// the grinding-metal spark family.
//
// X360 ARTIST bodies reconstructed here:
//   SparkArray::SparkBank::GetNewSpark        @0x82295478   (90 instr)
//   SparkArray::SparkBank::FreeUnusedBuckets  @0x82283B60   (44 instr)
//   SparkArray::SpawnSpark                    @0x822955E0   (211 instr)
//   SparkFrameData::Set                       -- inlined (Reset emits it 8x)
// and the four bodies the console INLINES into their single caller, re-outlined
// here at the shape the DWARF declares them:
//   SparkArray::Construct / SparkBank::Construct   <- ParticleModule::Prepare @0x8229BEA0
//   SparkArray::FreeUnusedBuckets                  <- BeginParticleRenderJob @0x8228A7C0
//   SparkArray::UpdateParams                       <- EffectsModule::Prepare @0x8229E690
//                                                     and ::Update @0x8229EC28
//   SparkArray::AcquireTexture / GetTexture        <- LoadFXBundle @0x8229C950 stage 12
//                                                     and SparkRenderer::Dispatch @0x8228BBC8
//   SparkRenderer::Construct                       <- ParticleModule::Prepare
//
// Every offset in this file is the console's own store or load; the derivations are
// spelled at each body. Nothing here is authored to "look like sparks".
// ============================================================================

#define CGS_ARTIST_UNITY_BRNSPARKRENDERER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Particles/Native/BrnSparkRenderer.cpp"
#define CGS_ARTIST_FILE_BRNSPARKRENDERER_H "..\\..\\..\\GameSource\\Effects/Particles/Native/BrnSparkRenderer.h"
#include "GameSource/Effects/Particles/Native/BrnSparkRenderer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/vertexbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/texture.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm3d.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasicColouredTexturedVertex.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"
#include "rw/math/vpu/matrix44affine_operation.h"           // Inverse, operator*
#include "rw/math/fpu/scalar_operation.h"                   // rw::math::fpu::Max
#include <cmath>                                            // std::sqrt (the console's fsqrts)

struct IDirect3DDevice9;
extern IDirect3DDevice9* gpD3DDevice;

namespace BrnParticle
{
namespace Native
{

// ---------------------------------------------------------------------------------------------
// The four-entry texture table. STATIC, not a member -- LoadFXBundle @0x8229C950 publishes into
// the fixed table at unk_82FAC230 with `addi r26, r26, 8` per array and the loop bound
// qword_82FAC250 (base + 0x20 == 4 * sizeof(ResourceHandle)), while separately advancing the
// SparkArray cursor by the array stride 0x90. SparkRenderer::Dispatch @0x8228BD00 loads the same
// base (`lis r11, unk_82FAC230@ha`) and indexes it by the batch's meArrayId.
// ---------------------------------------------------------------------------------------------
CgsResource::SafeResourceHandle<renderengine::Texture> SparkArray::maTextures[4];

// DWARF BrnSparkRenderer.cpp:34; ARTIST 0x8200DD54. The history moves on when its second sample is this old.
const f32 krSparkFrameQueueTimestepThreshold = 0.015625f;

// =============================================================================================
// SparkFrameData::Set -- inlined at every use.
//
// Reset @0x8227A610 emits this five-store sequence eight times, once per ring frame, always in
// this order: the four view rows to +0x00, the four projection rows to +0x40, the timestamp to
// +0x80 AND +0x84, then the view rows again to +0x90 (`addi r26, r3, 0x90`). Update @0x82283C10
// emits it once, on frame 0.
// =============================================================================================
void SparkFrameData::Set(rw::math::vpu::Matrix44Affine::InParam lViewMatrix,
                         rw::math::vpu::Matrix44::InParam       lProjectionMatrix,
                         f32                                    lfTimeStamp)
{
    mViewMatrix                       = lViewMatrix;
    mProjectionMatrix                 = lProjectionMatrix;
    mfTimeStamp                       = lfTimeStamp;
    mfTimeStampCopyForDebugBuildsOnly = lfTimeStamp;
    mViewMatrixCopyForDebugBuildsOnly = lViewMatrix;
}

// =============================================================================================
// SparkFrameDataSet::Reset @0x8227A610 -- 243 instructions, all of them the eight fully unrolled
// copies of the Set above (the frame bases the asm materialises are r3+0x00, +0xD0, +0x1A0, ...
// i.e. the 0xD0 stride, and each one writes +0x00/+0x40/+0x80/+0x84/+0x90).
//
// Collapsing the console's unrolled sequence back into a loop is the "re-roll unrolled loops"
// de-optimisation AGENTS.md requires; the stores, their order and their values are unchanged.
// =============================================================================================
void SparkFrameDataSet::Reset(rw::math::vpu::Matrix44Affine::InParam lViewMatrix,
                              rw::math::vpu::Matrix44::InParam       lProjectionMatrix,
                              f32                                    lfTimeStamp)
{
    for (u32 luFrame = 0; luFrame < knSparksMaxBlurFrames; ++luFrame)
    {
        maFrames[luFrame].Set(lViewMatrix, lProjectionMatrix, lfTimeStamp);
    }
}

// =============================================================================================
// SparkFrameDataSet::Update @0x82283C10.
//
// The motion-blur ring only takes a new SAMPLE when enough time has passed; frame 0 always tracks the live camera
// (0x822842D8..0x82284460). A delta of zero, a paused frame, takes the other arm.
// =============================================================================================
void SparkFrameDataSet::Update(rw::math::vpu::Matrix44Affine::InParam lCurrentViewMatrix,
                               rw::math::vpu::Matrix44::InParam       lCurrentProjectionMatrix,
                               f32                                    lfDeltaTime)
{
    if (lfDeltaTime == 0.0f)
    {
        // Time stands still but the camera moves (0x82283C2C..0x822842D4): rebuild the history from the unmodified
        // view copies, so that it keeps the motion it had behind the frame at luBaseFrame.
        const u32 luBaseFrame = 1;   // DWARF :1078

        static f32                    lafTimeStep[knSparksMaxBlurFrames - 1];   // DWARF :1080, 0x82FAD120
        static rw::math::vpu::Vector3 lPosStep[knSparksMaxBlurFrames - 1];      // DWARF :1081, 0x82FAD0B0
        static rw::math::vpu::Vector3 lVel[knSparksMaxBlurFrames - 1];          // DWARF :1082, 0x82FAD140
        for (u32 luCount = 0; luCount < knSparksMaxBlurFrames - 1; ++luCount)
        {
            const rw::math::vpu::Matrix44Affine lInvThis = rw::math::vpu::Inverse(maFrames[luCount].mViewMatrixCopyForDebugBuildsOnly);
            const rw::math::vpu::Matrix44Affine lInvPrev = rw::math::vpu::Inverse(maFrames[luCount + 1].mViewMatrixCopyForDebugBuildsOnly);
            lafTimeStep[luCount] = maFrames[luCount + 1].mfTimeStampCopyForDebugBuildsOnly - maFrames[luCount].mfTimeStampCopyForDebugBuildsOnly;
            lPosStep[luCount]    = lInvThis.wAxis - lInvPrev.wAxis;
            lVel[luCount]        = lPosStep[luCount] / lafTimeStep[luCount];
        }

        const rw::math::vpu::Matrix44Affine lInverseCurrView = rw::math::vpu::Inverse(lCurrentViewMatrix);
        const rw::math::vpu::Matrix44Affine lBaseView        = maFrames[luBaseFrame].mViewMatrixCopyForDebugBuildsOnly;
        const rw::math::vpu::Matrix44Affine lInverseBaseView = rw::math::vpu::Inverse(lBaseView);

        maFrames[0].mViewMatrix       = lCurrentViewMatrix;
        maFrames[0].mProjectionMatrix = lCurrentProjectionMatrix;
        maFrames[0].mfTimeStamp       = maFrames[luBaseFrame].mfTimeStampCopyForDebugBuildsOnly;

        for (u32 luCount = luBaseFrame; luCount < knSparksMaxBlurFrames; ++luCount)
        {
            const rw::math::vpu::Matrix44Affine lInverseView = rw::math::vpu::Inverse(maFrames[luCount].mViewMatrixCopyForDebugBuildsOnly);
            rw::math::vpu::Matrix44Affine lReconstructedInvViewMatrix = lInverseView * lBaseView * lInverseCurrView;
            const rw::math::vpu::Vector3 lLinearVelocity = lInverseBaseView.wAxis - lInverseView.wAxis;
            // The PS3 build expands one SetRow here (matrix44affine_type_inline.h:349): SetW takes the row by value, which gives ARTIST
            // its own copies in the Inverse below (0x822841E4..0x82284234).
            lReconstructedInvViewMatrix.SetW(lInverseCurrView.wAxis - lLinearVelocity);

            maFrames[luCount - luBaseFrame].mViewMatrix       = rw::math::vpu::Inverse(lReconstructedInvViewMatrix);
            maFrames[luCount - luBaseFrame].mfTimeStamp       = maFrames[luCount].mfTimeStampCopyForDebugBuildsOnly;
            maFrames[luCount - luBaseFrame].mProjectionMatrix = lCurrentProjectionMatrix;
        }

        for (u32 luCountB = knSparksMaxBlurFrames - luBaseFrame; luCountB < knSparksMaxBlurFrames; ++luCountB)   // DWARF :1117
        {
            maFrames[luCountB].mfTimeStamp = maFrames[luCountB - 1].mfTimeStamp;
        }
    }
    else
    {
        const f32 lfCurrentTime = maFrames[0].mfTimeStamp + lfDeltaTime;

        if ((lfCurrentTime - maFrames[1].mfTimeStamp) >= krSparkFrameQueueTimestepThreshold)
        {
            for (u32 lnCount = knSparksMaxBlurFrames - 1; lnCount > 0; --lnCount)   // DWARF :1134
            {
                maFrames[lnCount] = maFrames[lnCount - 1];
            }
        }

        maFrames[0].Set(lCurrentViewMatrix, lCurrentProjectionMatrix, lfCurrentTime);
    }
}

// =============================================================================================
// SparkArray::SparkBank::Construct -- inlined into ParticleModule::Prepare @0x8229C164..0x8229C210
// as four identical four-word records per array:
//     stw 0,      0(bank)      mpBuckets       = 0
//     stw mgr,    4(bank)      mpBucketManager = &module.mBucketManager
//     stw 0,      8(bank)      muNumBuckets    = 0
//     stw 0x7D0/0x3E8, 0xC(bank)  muMaxNumSparks = 2000 (regular) / 1000 (crash)
// The two caps are `li r7, 0x7D0` and `li r8, 0x3E8`, hoisted once and reused by all four arrays.
// =============================================================================================
void SparkArray::SparkBank::Construct(FXBucketManager* lpBucketManager, bool lbIsCrashBank)
{
    // ParticleModule::Prepare's own two literals.
    const u32 KU_MAX_SPARKS_REGULAR = 2000;  // li r7, 0x7D0
    const u32 KU_MAX_SPARKS_CRASH   = 1000;  // li r8, 0x3E8

    mpBucketManager = lpBucketManager;   // PS3 :89
    mpBuckets       = 0;                 // PS3 :90
    muNumBuckets    = 0;
    muMaxNumSparks  = lbIsCrashBank ? KU_MAX_SPARKS_CRASH : KU_MAX_SPARKS_REGULAR;
}

// =============================================================================================
// SparkArray::SparkBank::GetNewSpark @0x82295478.
//
// Three outcomes, in the console's own order:
//   * the head bucket exists and has room  -> take a slot from it;
//   * the bank is below its spark cap      -> borrow another bucket from the manager, push it at
//                                             the head, ++muNumBuckets, take a slot from it;
//   * the bank is at its cap               -> RECYCLE: unlink the list's TAIL (the oldest
//                                             bucket), move it to the head, rewind its write
//                                             cursor to 0 and take a slot from it.
// The cap test is `mulli r11, muNumBuckets, 0x9C ; cmplw muMaxNumSparks ; bge` -- i.e. the cap is
// compared against the bucket count times SparkBucket::KuMaxNumParticles (156), not against a
// live spark count.
//
// The head-insert is the generic doubly-linked "insert before head" the console emits at both
// sites, `head->mpPreviousBucket` guard included; in a list only ever built by this function that
// pointer is null on the head, so the guarded arm never runs -- reproduced because it is what the
// binary does, not because it can fire.
//
// [!] THE RECYCLED BUCKET IS *NOT* CLEARED. The console rewinds only mu16NextPositionInBucket
//     (`sth 0, 0xE(bucket)`); mu16NumberOfParticlesInBucket and mfFinalParticleBirthTime keep
//     their old values, so the recycled bucket keeps reporting a full particle count while its
//     slots are overwritten from the start. That is the console's behaviour, not an omission.
// =============================================================================================
// Both arms can leave without a bucket, so the return tests for one once more (0x82295528..0x82295530).
BrnSpark* SparkArray::SparkBank::GetNewSpark(f32 lfBirthTime)
{
    SparkBucket* lpCurrentBucket = mpBuckets;                                // DWARF BrnSparkRenderer.cpp:160

    if (lpCurrentBucket != 0 && lpCurrentBucket->HasFreeParticles())
    {
        return lpCurrentBucket->GetNewParticle(lfBirthTime);
    }

    if ((SparkBucket::KuMaxNumParticles * muNumBuckets) < muMaxNumSparks)
    {
        // Room under the cap: borrow one more bucket and push it at the head.
        lpCurrentBucket = mpBucketManager->AllocateBucket<SparkBucket>();
        if (lpCurrentBucket != 0)
        {
            lpCurrentBucket->InsertBefore(mpBuckets);
            mpBuckets = lpCurrentBucket;
            ++muNumBuckets;
        }
    }
    else
    {
        if (lpCurrentBucket == 0)
        {
            return 0;
        }

        // At the cap: walk to the list tail (the oldest bucket) and recycle it to the head.
        while (lpCurrentBucket->GetNextBucket() != 0)
        {
            lpCurrentBucket = lpCurrentBucket->GetNextBucket();
        }

        lpCurrentBucket->Isolate();
        lpCurrentBucket->InsertBefore(mpBuckets);
        mpBuckets = lpCurrentBucket;
        lpCurrentBucket->RecycleBucket();
    }

    if (lpCurrentBucket == 0)
    {
        return 0;
    }

    return lpCurrentBucket->GetNewParticle(lfBirthTime);
}

// SparkArray::SparkBank::FreeUnusedBuckets @0x82283B60.
//
// Walk the whole bucket list once (the `next` pointer is cached BEFORE the node can be moved) and
// give back every bucket whose YOUNGEST particle has already expired:
//     if ( bucket->mfFinalParticleBirthTime + lfLifetime < lfCurrentTime )
// mfFinalParticleBirthTime is the running MAXIMUM birth time FXBucket::GetNewParticle keeps (its
// fsel), so the test is "even the newest spark in this bucket is dead".
//
// The give-back is spelled inline: unlink from the bank's list, push at the manager's free-list
// head, ++manager.muNumFreeBuckets, --muNumBuckets. The console does NOT Clear() the returned
// bucket -- FXBucketManager::AllocateBucket does that when it hands it out again.
// =============================================================================================
void SparkArray::SparkBank::FreeUnusedBuckets(f32 lfCurrentTime, f32 lfLifetime)
{
    SparkBucket* lpBucket = mpBuckets;
    while (lpBucket != 0)
    {
        SparkBucket* const lpNextBucket = static_cast<SparkBucket*>(lpBucket->mpNextBucket);

        if ((lpBucket->mfFinalParticleBirthTime + lfLifetime) < lfCurrentTime)
        {
            if (mpBuckets == lpBucket)
                mpBuckets = static_cast<SparkBucket*>(lpBucket->mpNextBucket);

            FXBucketManager* const lpManager = mpBucketManager;

            if (lpBucket->mpPreviousBucket != 0)
                lpBucket->mpPreviousBucket->mpNextBucket = lpBucket->mpNextBucket;
            if (lpBucket->mpNextBucket != 0)
                lpBucket->mpNextBucket->mpPreviousBucket = lpBucket->mpPreviousBucket;

            lpBucket->mpNextBucket = lpManager->mpFreeList;
            if (lpManager->mpFreeList != 0)
                lpManager->mpFreeList->mpPreviousBucket = lpBucket;
            lpManager->mpFreeList = lpBucket;
            lpBucket->mpPreviousBucket = 0;

            ++lpManager->muNumFreeBuckets;
            --muNumBuckets;
        }

        lpBucket = lpNextBucket;
    }
}

// =============================================================================================
// SparkArray::Construct -- inlined into ParticleModule::Prepare. The console writes NOTHING here
// but the two bank records: no colour, no lifetime, no scalar and no texture name. Every other
// member is published by UpdateParams, which EffectsModule::Prepare runs before the first frame
// and EffectsModule::Update re-runs every step.
//
// leArrayId is the DWARF's second parameter and is unread by the X360 body (the array's identity
// is its index in the module's maSparks[4]); it is kept so the declaration matches the DWARF and
// so the call sites read as the console's.
// =============================================================================================
void SparkArray::Construct(FXBucketManager* lpBucketManager, ESparkArrayID leArrayId)
{
    (void)leArrayId;
    mRegularBank.Construct(lpBucketManager, false);
    mCrashBank.Construct(lpBucketManager, true);
}

// DWARF BrnSparkRenderer.cpp:124.
void SparkArray::SparkBank::Prepare()
{
}

// DWARF BrnSparkRenderer.cpp:324.
bool SparkArray::Prepare()
{
    mRegularBank.Prepare();
    mCrashBank.Prepare();
    return true;
}

// =============================================================================================
// SparkArray::FreeUnusedBuckets -- inlined into BeginParticleRenderJob @0x8228A7C0, which walks
// the four arrays from `module + 38160` (== +0x9510 == &maSparks[0].mafLifetimes[0]) with a 144
// byte stride, computes the longest of the four lifetimes with three fsels
//     fsel f0,  (l0 - l1), l0, l1        ; max(l0, l1)
//     fsel f13, (l2 - l3), l2, l3        ; max(l2, l3)
//     fsel f2,  (f0 - f13), f0, f13      ; max of those
// and hands that to BOTH banks together with the current time.
// =============================================================================================
void SparkArray::FreeUnusedBuckets(f32 lfCurrentTime)
{
    const f32 lfMaxSparkLifeTime01 = rw::math::fpu::Max(mafLifetimes[0], mafLifetimes[1]);
    const f32 lfMaxSparkLifeTime23 = rw::math::fpu::Max(mafLifetimes[2], mafLifetimes[3]);
    const f32 lfMaxSparkLifeTime   = rw::math::fpu::Max(lfMaxSparkLifeTime01, lfMaxSparkLifeTime23);

    mRegularBank.FreeUnusedBuckets(lfCurrentTime, lfMaxSparkLifeTime);
    mCrashBank.FreeUnusedBuckets(lfCurrentTime, lfMaxSparkLifeTime);
}

// =============================================================================================
// SparkArray::AcquireTexture / GetTexture -- inlined into LoadFXBundle stage 12 and into
// SparkRenderer::Dispatch. Both carry the same bounds assert on the array id; the console's
// strings are "( leArrayId >= 0 ) && ( leArrayId < eSparkArray_Max )" at BrnSparkRenderer.h:229
// (the publish, `li r5, 0xE5`) and :240 (the read, `li r5, 0xF0`).
// =============================================================================================

// SparkArray::GetTexture is header-inline (BrnSparkRenderer.h:240, DWARF :221).


// =============================================================================================
// SparkArray::SpawnSpark @0x822955E0 (DWARF BrnSparkRenderer.cpp:411): launch one spark.
//
// A spark is stored once and evaluated analytically when it is drawn (SparkArray::RenderBank), so its bounce is solved
// here. The vertical velocity scale ramps from mfDragInitialVelocityScale to mfDragTerminalVelocityScale over
// mfDragDuration, then stays. Each phase gives a quadratic A*t*t + B*t + C for the time the spark reaches the plane:
// index 0 is the ramp, accepted when its root lies within the duration, index 1 the time after it. The accepted root
// fills the w lanes: the velocity's with the vertical speed after the bounce, the position's with the height from which
// that second trajectory starts. Without a root both keep the y value the two SetComponent calls put there.
// =============================================================================================
void SparkArray::SpawnSpark(rw::math::vpu::Vector3::InParam lSpawnPosition,
                            rw::math::vpu::Vector3::InParam lSpawnVelocity,
                            f32  lfSize,
                            f32  lfCurrentTime,
                            f32  lfTimeSinceEvent,
                            f32  lfBirthTimeOffset,
                            f32  lrHeightAbovePlane,
                            bool lbCrashBank)
{
    CGS_ASSERT_AT(lrHeightAbovePlane == lrHeightAbovePlane, "lrHeightAbovePlane == lrHeightAbovePlane", CGS_ARTIST_UNITY_BRNSPARKRENDERER_CPP_FILE, 416);
    CGS_ASSERT_AT(mfGravityStrength == mfGravityStrength, "mfGravityStrength == mfGravityStrength", CGS_ARTIST_UNITY_BRNSPARKRENDERER_CPP_FILE, 417);

    SparkBank* lpBank = lbCrashBank ? &mCrashBank : &mRegularBank;
    BrnSpark* lpSpark = lpBank->GetNewSpark(lfCurrentTime - lfTimeSinceEvent + lfBirthTimeOffset);

    if (lpSpark)
    {
        rw::math::vpu::Vector4 lSpawnPosition4(lSpawnPosition.mV);
        rw::math::vpu::Vector4 lSpawnVelocity4(lSpawnVelocity.mV);
        lSpawnPosition4.SetComponent(rw::math::vpu::VectorAxisW, lSpawnPosition4.GetY());
        lSpawnVelocity4.SetComponent(rw::math::vpu::VectorAxisW, lSpawnVelocity4.GetY());

        const f32 lfG  = mfGravityStrength;
        const f32 lfV0 = mfDragInitialVelocityScale;
        const f32 lfV1 = mfDragTerminalVelocityScale;
        const f32 lfTm = mfDragDuration;
        const f32 lfVy = lSpawnVelocity.GetY();

        // 0.5f 0x82001DA0, 2.0f 0x82001D9C, 4.0f 0x82004EF4, 1.0f 0x82001C98, 0.0f 0x82001CC0.
        const f32 lfA0 = (lfV1 - lfV0) * lfVy / (2.0f * lfTm) + 0.5f * lfG;
        const f32 lfB0 = lfVy * lfV0;
        const f32 lfC0 = lrHeightAbovePlane;

        const f32 lfA1 = 0.5f * lfG;
        const f32 lfB1 = lfVy * lfV1;
        const f32 lfC1 = lrHeightAbovePlane - 0.5f * (lfVy * (lfV1 - lfV0) * lfTm);

        const f32 lfBBminus4AC0 = lfB0 * lfB0 - 4.0f * lfA0 * lfC0;
        f32 lfBBminus4AC1 = lfB1 * lfB1 - 4.0f * lfA1 * lfC1;

        if (lfBBminus4AC0 >= 0.0f)
        {
            const f32 lfSqrtBBminus4AC0 = std::sqrt(lfBBminus4AC0);
            const f32 lfT = (-lfB0 - lfSqrtBBminus4AC0) / (2.0f * lfA0);

            if (lfT <= lfTm)
            {
                const f32 lfR = -mfBounceStrength;
                const f32 lfNewSpawnV = lfVy * lfR + (lfR - 1.0f) * lfT * lfTm * lfG / ((lfV1 - lfV0) * lfT + lfTm * lfV0);
                const f32 lfNewSpawnY = lSpawnPosition.GetY() + (lfVy - lfNewSpawnV) * lfT * lfV0
                                      + (lfVy - lfNewSpawnV) * (lfV1 - lfV0) * lfT * lfT / (2.0f * lfTm);
                lSpawnPosition4.SetW(lfNewSpawnY);
                lSpawnVelocity4.SetW(lfNewSpawnV);

                // DWARF declares this one without const: a bounce during the ramp rules the second root out
                // (0x82295830 branches past its test).
                lfBBminus4AC1 = -1.0f;
            }
        }

        if (lfBBminus4AC1 >= 0.0f)
        {
            const f32 lfSqrtBBminus4AC1 = std::sqrt(lfBBminus4AC1);
            const f32 lfT = (-lfB1 - lfSqrtBBminus4AC1) / (2.0f * lfA1);

            if (lfT >= lfTm)
            {
                const f32 lfR = -mfBounceStrength;
                const f32 lfNewSpawnV = lfVy * lfR + (lfR - 1.0f) / lfV1 * lfT * lfG;
                const f32 lfNewSpawnY = lSpawnPosition.GetY()
                                      + (0.5f * ((lfV1 - lfV0) * lfTm) - lfT * lfV1) * (lfNewSpawnV - lfVy);
                lSpawnPosition4.SetW(lfNewSpawnY);
                lSpawnVelocity4.SetW(lfNewSpawnV);
            }
        }

        // ARTIST 0x822958EC..0x82295908 compares the position's y and w lanes and never reads the answer.
        lSpawnPosition4.GetY() == lSpawnPosition4.GetW();

        lpSpark->mPosition = lSpawnPosition4;
        lpSpark->mVelocity = lSpawnVelocity4;
        lpSpark->mfSize = lfSize;
    }
}

// =============================================================================================
// SparkRenderer::Construct -- inlined into ParticleModule::Prepare as the single
// `stwx r27, r31, 0x94C0`. The heap argument the DWARF declares is unread by the X360 body
// (identical to TrailRenderer::Construct beside it).
// =============================================================================================
void SparkRenderer::Construct(CgsMemory::HeapMalloc* lpHeapMalloc, CgsGraphics::Im3d* lpRenderer)
{
    (void)lpHeapMalloc;
    mpRenderer = lpRenderer;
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

#undef CGS_ARTIST_FILE_BRNSPARKRENDERER_H
