// The debris job's own object (ARTIST 0x82C08298..0x82C08BFC): DebrisUpdateJob::Execute, and the integrator of BrnDebrisRenderer.cpp's
// job half, one bucket at a time. The asserts name the original files.
#include "GameShared/Jobs/CgsJobAssert.h"   // first: the headers below assert in the job form
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON: ARTIST runs it first (CRT slot 0x82CD3D08)
#include "GameSource/SceneManagerConstants.h"                // CgsSceneManager::K_DEFAULT_PADDING (0x82CD3D0C)
#define CGS_ARTIST_FXBUCKETS_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\effects\\particles\\native\\FXBuckets.h"   // 0x82188BE0
#include "GameSource/Effects/Particles/Native/BrnDebrisConstants.h"
#include "GameSource/Effects/Particles/Native/BrnDebrisArrayLite.h"
#include "GameSource/Effects/BrnCrashTriangleCache.h"
#include "rw/math/vpu/vector3_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"
#include "SDKs/EATech/include/rw/math/vpu/vec_float_operation.h"

#define CGS_ARTIST_BRNDEBRISRENDERER_CPP_FILE "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameSource\\Effects\\Particles\\Native\\BrnDebrisRenderer.cpp"   // 0x82188C90
#define CGS_ARTIST_DEBRISUPDATEJOB_CPP_FILE "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameSource\\Jobs\\DebrisUpdate\\DebrisUpdateJob.cpp"         // 0x82188AD0

namespace BrnParticle
{
namespace Native
{

    // DWARF BrnDebrisRenderer.cpp:51 (its values are at ARTIST 0x82F93D08): one lifetime for each index modulo four.
    const f32 KAF_DEBRIS_LIFETIMES[4] = { 7.0f, 9.000000953674316f, 7.999999046325684f, 10.0f };

    // ARTIST 0x82C08410. The locals' names are ours: DWARF has no debris job.
    bool BrnDebrisArrayLite::UpdateDebrisBucket(BrnDebrisArray::DebrisBucket* lpBucket, const BrnEffects::BrnCrashTriangleCache* lpTriCache, rw::math::vpu::VecFloat::InParam lfTimeStep,
                                                f32 lfCurrentTime, bool lbCollisionEnabled, CgsNumeric::Random* lpRandom,
                                                Vector3::InParam lvBounciness, rw::math::vpu::VecFloat::InParam lfDragResistance)
    {
        CGS_ASSERT_AT(lpBucket != NULL, "lpBucket != NULL", CGS_ARTIST_BRNDEBRISRENDERER_CPP_FILE, 768);
        CGS_ASSERT_AT(((uint32_t)lpBucket & 0xf) == 0, "( (uint32_t)lpBucket & 0xf ) == 0", CGS_ARTIST_BRNDEBRISRENDERER_CPP_FILE, 769);
        CGS_ASSERT_AT(lpTriCache != NULL, "lpTriCache != NULL", CGS_ARTIST_BRNDEBRISRENDERER_CPP_FILE, 770);
        CGS_ASSERT_AT(lfTimeStep > 0.0f, "lfTimeStep > 0.0f", CGS_ARTIST_BRNDEBRISRENDERER_CPP_FILE, 771);

        u8                                          lau8LiveParticles[BrnDebrisArray::DebrisBucket::KuMaxNumParticles];
        BrnEffects::BrnCrashLineTriangleCacheFormat laLines[BrnDebrisArray::DebrisBucket::KuMaxNumParticles];
        u32                                         luNumLines = 0;

        const rw::math::vpu::VecFloat lfDamping     = rw::math::vpu::GetVecFloat_One() - lfDragResistance * lfTimeStep;
        const Vector3                 lvGravityStep = kvGravity * lfTimeStep;

        for (u8 luParticle = 0; luParticle < lpBucket->NumParticlesInBucket(); luParticle++)
        {
            const f32  lfAge           = lfCurrentTime - lpBucket->GetParticleBirthTime(luParticle);
            const f32  lfLifetime      = KAF_DEBRIS_LIFETIMES[luParticle & 3];
            BrnDebris& lDebrisToUpdate = lpBucket->GetParticleData(luParticle);

            if (lfAge > 0.0f && lfAge <= lfLifetime && lDebrisToUpdate.muBounceCount != 0)
            {
                const Vector3 lvPosition    = lDebrisToUpdate.mPositionPlusRotVel.GetVector3();
                const Vector3 lvVelocity    = (lDebrisToUpdate.mVelocityPlusScale.GetVector3() + lvGravityStep) * lfDamping;
                const Vector3 lvNewPosition = lvPosition + lvVelocity * lfTimeStep;

                lau8LiveParticles[luNumLines] = luParticle;
                laLines[luNumLines].Initialise(lvPosition, lvNewPosition);
                luNumLines++;

                lDebrisToUpdate.mAxisPlusAngle.SetPlus(
                    lDebrisToUpdate.mAxisPlusAngle.GetPlus()
                    + lDebrisToUpdate.mPositionPlusRotVel.GetPlus() * rw::math::vpu::Magnitude(lvNewPosition - lvPosition));
                lDebrisToUpdate.mPositionPlusRotVel.SetVector3(lvNewPosition);
                lDebrisToUpdate.mVelocityPlusScale.SetVector3(lvVelocity);
            }
        }

        if (luNumLines == 0)
            return false;

        if (lbCollisionEnabled && !lpTriCache->IsEmpty())
        {
            lpTriCache->CollideWithTriangleCache(laLines, luNumLines);

            const rw::math::vpu::VecFloat lfContactFraction(0.95f);
            const Vector3                 lvZero = rw::math::vpu::GetVector3_Zero();
            for (u32 luLine = 0; luLine < luNumLines; luLine++)
            {
                const BrnEffects::BrnCrashLineTriangleCacheFormat& lLine = laLines[luLine];
                if (lLine.mLineIntersectNormalPlusLineParms.GetVector3() != lvZero)
                {
                    BrnDebris& lDebrisToUpdate = lpBucket->GetParticleData(lau8LiveParticles[luLine]);
                    CGS_ASSERT_AT(lDebrisToUpdate.muBounceCount != 0, "lDebrisToUpdate.muBounceCount != 0",
                                  CGS_ARTIST_BRNDEBRISRENDERER_CPP_FILE, 860);

                    // Back to 95% of the way to the contact.
                    lDebrisToUpdate.mPositionPlusRotVel.SetVector3(
                        lLine.mLineStartPosition
                        + (lLine.mLineEndPos - lLine.mLineStartPosition)
                              * (lLine.mLineIntersectNormalPlusLineParms.GetPlus() * lfContactFraction));

                    // The reflected velocity, damped by the bounciness and a random factor.
                    const Vector3& lvNormal = lLine.mLineIntersectNormalPlusLineParms.GetVector3();
                    lDebrisToUpdate.mVelocityPlusScale.SetVector3(
                        lDebrisToUpdate.mVelocityPlusScale.GetVector3()
                        - lvNormal * rw::math::vpu::GetVecFloat_Two()
                              * rw::math::vpu::Dot(lvNormal, lDebrisToUpdate.mVelocityPlusScale.GetVector3()));
                    const rw::math::vpu::VecFloat lfBounceFactor = lpRandom->RandomFloat(0.6f, 1.0f);
                    lDebrisToUpdate.mVelocityPlusScale.SetVector3(lDebrisToUpdate.mVelocityPlusScale.GetVector3() * lvBounciness * lfBounceFactor);

                    // A sideways kick in proportion to the rebound.
                    const Vector3 lvKick = Vector3(lpRandom->RandomFloat(), 0.5f, lpRandom->RandomFloat()) - rw::math::vpu::GetVecFloat_Half();
                    lDebrisToUpdate.mVelocityPlusScale.SetVector3(lDebrisToUpdate.mVelocityPlusScale.GetVector3()
                                                                  + lvKick * lDebrisToUpdate.mVelocityPlusScale.GetY());

                    lDebrisToUpdate.muBounceCount--;
                }
            }
        }
        return true;
    }

    // ARTIST 0x82C08B58.
    void BrnDebrisArrayLite::Update(const BrnEffects::BrnCrashTriangleCache* lpTriCache, f32 lfTimeStep,
                                    f32 lfCurrentTime, CgsNumeric::Random* lpRandom)
    {
        const rw::math::vpu::VecFloat lvTimeStep(lfTimeStep);
        const rw::math::vpu::VecFloat lvDragResistance(mfDragResistance);

        for (BrnDebrisArray::DebrisBucket* lpBucket = mpBucketList; lpBucket != NULL; lpBucket = lpBucket->GetNextBucket())
        {
            UpdateDebrisBucket(lpBucket, lpTriCache, lvTimeStep, lfCurrentTime, mbCollisionEnabled, lpRandom, mBounciness, lvDragResistance);
        }
    }
}
}

// ARTIST 0x82C08298.
void DebrisUpdateJob::Execute(DebrisUpdateJobData* lpJobData)
{
    CgsNumeric::Random*                      lpRandom      = &lpJobData->mRandom;
    const u32                                luNumArrays   = lpJobData->muNumDebrisArrays;
    const f32                                lfCurrentTime = lpJobData->mfCurrentTime;
    const BrnEffects::BrnCrashTriangleCache* lpTriCache    = lpJobData->mpTriCache;
    const f32                                lfTimeStep    = lpJobData->mfTimeStep;

    CGS_ASSERT_AT((luNumArrays > 0) && (luNumArrays <= DebrisUpdateJobData::KU_NUM_DEBRIS_ARRAYS_PER_JOB),
                  "( luNumArrays > 0 ) && ( luNumArrays <= DebrisUpdateJobData::KU_NUM_DEBRIS_ARRAYS_PER_JOB )",
                  CGS_ARTIST_DEBRISUPDATEJOB_CPP_FILE, 47);

    for (u32 luArray = 0; luArray < luNumArrays; luArray++)
    {
        lpJobData->maDebrisArrays[luArray].Update(lpTriCache, lfTimeStep, lfCurrentTime, lpRandom);
    }
}
