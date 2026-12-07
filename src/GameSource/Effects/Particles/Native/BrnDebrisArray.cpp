#include "SharedClasses/Graphics/BrnVFXMeshCollectionResourceType.h"
#include "GameSource/Effects/Particles/Native/BrnDebrisArray.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT

#include <cmath>                                      // std::floor (de-inlined Floor/IntFloor)
#define CGS_ARTIST_FILE_BRNDEBRISRENDERER_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Particles/Native/BrnDebrisRenderer.cpp"

// Out-of-line bodies for BrnParticle::Native::BrnDebrisArray, reconstructed store-for-store
// from the X360 ARTIST asm:
//   Construct           @ 0x8227A3D0
//   FreeExpiredBuckets  @ 0x82281CE0
//   ClearAllBuckets     @ 0x8227E3D0
//
// The used bucket list and the pool free list are intrusive doubly-linked lists threaded
// through each bucket's FXBucketBase head (mpPreviousBucket/mpNextBucket) and the
// FXBucketManager (mpFreeList/muNumFreeBuckets); see BrnDebrisArray.h for the layout map.

// Asserts pass __FILE__; ARTIST's reads "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Particles/Native/BrnDebrisRenderer.cpp".

namespace BrnParticle
{
namespace Native
{
    // The five debris parameter presets are DECLARED in BrnDebrisArray.h and DEFINED in
    // BrnDebrisRenderer.cpp, recovered from the console image. Construct indexes the table
    // by EDebrisArrayID.

    namespace
    {
        // Push a bucket onto the FRONT of the intrusive used list. GetNewDebris's two relink
        // arms emit this identical sequence twice over (the compiler inlined the helper at
        // both sites); de-inlined here. The head's own mpPreviousBucket is carried across
        // rather than assumed null -- that is what the console does.
        void LinkBucketAtFront( BrnDebrisArray::DebrisBucket*& lrpHead,
                                BrnDebrisArray::DebrisBucket*  lpBucket )
        {
            lpBucket->mpNextBucket = lrpHead;

            if ( lrpHead )
            {
                lpBucket->mpPreviousBucket = lrpHead->mpPreviousBucket;
                if ( lrpHead->mpPreviousBucket )
                    lrpHead->mpPreviousBucket->mpNextBucket = lpBucket;
                lrpHead->mpPreviousBucket = lpBucket;
            }
            else
            {
                lpBucket->mpPreviousBucket = 0;
            }

            lrpHead = lpBucket;
        }
    }

    // ------------------------------------------------------------------------
    // BrnDebrisArray::Construct @ 0x8227A3D0
    // ------------------------------------------------------------------------
    void BrnDebrisArray::Construct(FXBucketManager* lpBucketManager, EDebrisArrayID leDebrisType)
    {
        CGS_ASSERT_AT( ( leDebrisType >= 0 ) && ( leDebrisType < eDebrisArray_Max ),
            "( leDebrisType >= 0 ) && ( leDebrisType < eDebrisArray_Max )",
                CGS_ARTIST_FILE_BRNDEBRISRENDERER_CPP, 182 /* ARTIST 0x8227A408 */);


        mpParams = &_gaDebrisArrayParams[leDebrisType];

        CGS_ASSERT_AT( mpParams->mnNumParticles > 0,
            "mpParams->mnNumParticles > 0",
                CGS_ARTIST_FILE_BRNDEBRISRENDERER_CPP, 185 /* ARTIST 0x8227A44C */);


        mpBucketManager = lpBucketManager;
        mpBuckets       = 0;
        muNumBuckets    = 0;
    }

    // ------------------------------------------------------------------------
    // BrnDebrisArray::FreeExpiredBuckets @ 0x82281CE0
    //
    // maxLifetime is 10.0s when running at 30Hz, 2.0s otherwise; a bucket expires once its
    // final particle birth time is no later than (lfCurrentTime - maxLifetime). Each expired
    // bucket is unlinked from the used list and pushed onto the front of the pool free list.
    // ------------------------------------------------------------------------
    void BrnDebrisArray::FreeExpiredBuckets(f32 lfCurrentTime, bool lbIsRunningAt30Hz)
    {
        f32 lfDebrisMaxLifetime = 10.0f;
        if ( !lbIsRunningAt30Hz )
            lfDebrisMaxLifetime = 2.0f;

        const f32 lfCutOffTime = lfCurrentTime - lfDebrisMaxLifetime;

        FXBucketBase* lpBucket = mpBuckets;
        if ( lpBucket )
        {
            do
            {
                FXBucketBase* lpNextBucket = lpBucket->mpNextBucket;

                if ( lpBucket->mfFinalParticleBirthTime <= lfCutOffTime )
                {
                    if ( lpBucket == mpBuckets )
                        mpBuckets = static_cast<DebrisBucket*>( lpNextBucket );

                    FXBucketManager* lpManager = mpBucketManager;

                    // Unlink from the used list.
                    if ( lpBucket->mpPreviousBucket )
                        lpBucket->mpPreviousBucket->mpNextBucket = lpBucket->mpNextBucket;
                    if ( lpBucket->mpNextBucket )
                        lpBucket->mpNextBucket->mpPreviousBucket = lpBucket->mpPreviousBucket;

                    // Push onto the front of the pool free list.
                    lpBucket->mpNextBucket = lpManager->mpFreeList;
                    if ( lpManager->mpFreeList )
                        lpManager->mpFreeList->mpPreviousBucket = lpBucket;
                    lpManager->mpFreeList     = lpBucket;
                    lpBucket->mpPreviousBucket = 0;
                    ++lpManager->muNumFreeBuckets;

                    --muNumBuckets;
                }

                lpBucket = lpNextBucket;
            }
            while ( lpBucket );
        }
    }

    // ------------------------------------------------------------------------
    // BrnDebrisArray::ClearAllBuckets @ 0x8227E3D0
    //
    // Drain the entire used list back onto the pool free list, then zero the live count.
    // ------------------------------------------------------------------------
    void BrnDebrisArray::ClearAllBuckets()
    {
        while ( mpBuckets )
        {
            DebrisBucket* lpBucket = mpBuckets;
            mpBuckets = static_cast<DebrisBucket*>(lpBucket->mpNextBucket);
            mpBucketManager->FreeBucket(lpBucket);
        }

        muNumBuckets = 0;
    }

    // ------------------------------------------------------------------------
    // BrnDebrisArray::GetNewDebris @ 0x82294C50 (DWARF BrnDebrisRenderer.cpp:253, local lpCurrentBucket)
    //
    // Claim the next free debris slot. Three arms, in the console's own order:
    //   (a) the head bucket still has room  -> use it;
    //   (b) the array is still under its particle budget -> pull a fresh bucket off the
    //       pool free list and push it onto the FRONT of the used list, ++muNumBuckets;
    //   (c) the budget is spent -> walk to the OLDEST bucket (the used list's tail),
    //       unlink it, re-push it at the front and rewind its write cursor. The console neither
    //       Clear()s the recycled bucket nor touches muNumBuckets / mu16NumberOfParticlesInBucket,
    //       so the recycled bucket keeps its live count and overwrites its own oldest particles.
    // Returns NULL only when the pool itself is exhausted (arm (b) with no free bucket, or
    // arm (c) with no used bucket at all).
    //
    // The bucket list members are FXBucket's own (HasFreeParticles, GetNextBucket, Isolate,
    // InsertBefore, RecycleBucket: DWARF FXBuckets.h:166..:276), as DWARF's call list for this
    // function names them. The budget test multiplies muNumBuckets by the bucket's capacity
    // (FXBucket<BrnDebris,32>::KuMaxNumParticles == 96, the console's immediate); the
    // static_assert below re-derives it, so a change to BrnDebris's layout cannot silently
    // move the budget.
    // ------------------------------------------------------------------------
    // [Remaining difference, 93.5: the placement of the shared `li r3,0 ; b epilogue` block. ARTIST lays it after the
    //  cap-reached arm's null test (0x82294D0C `cmplwi r3,0 ; bne 0x82294D1C`, block at 0x82294D14) with the allocation
    //  failure branching forward to it (0x82294CB0 `beq 0x82294D14`); the XDK keeps the first `return 0` block it meets
    //  and merges the later one into it, so ours sits before the cap arm. The allocation failure as the `else` of the
    //  success test is the closest layout found (91.4 -> 93.5); see SparkBank::GetNewSpark, the same shape.]
    BrnDebris* BrnDebrisArray::GetNewDebris(f32 lfBirthTime)
    {
        CGS_STATIC_ASSERT(( DebrisBucket::KuMaxNumParticles == 96),
                       "the debris bucket holds 96 particles (the console's own immediate)" );

        DebrisBucket* lpCurrentBucket = mpBuckets;

        if ( lpCurrentBucket && lpCurrentBucket->HasFreeParticles() )
        {
            // The head bucket has room.
        }
        else if ( ( DebrisBucket::KuMaxNumParticles * muNumBuckets ) < static_cast<u32>( mpParams->mnNumParticles ) )
        {
            // (b) Room in the budget: take a fresh bucket from the pool.
            lpCurrentBucket = mpBucketManager->AllocateBucket<DebrisBucket>();
            if ( lpCurrentBucket )
            {
                lpCurrentBucket->InsertBefore( mpBuckets );
                mpBuckets = lpCurrentBucket;
                ++muNumBuckets;
            }
            else
            {
                return 0;
            }
        }
        else
        {
            // (c) Budget spent: recycle the oldest bucket, which is the list's tail.
            if ( !lpCurrentBucket )
                return 0;

            while ( lpCurrentBucket->GetNextBucket() )
                lpCurrentBucket = lpCurrentBucket->GetNextBucket();

            lpCurrentBucket->Isolate();
            lpCurrentBucket->InsertBefore( mpBuckets );
            mpBuckets = lpCurrentBucket;
            lpCurrentBucket->RecycleBucket();
        }

        return lpCurrentBucket->GetNewParticle( lfBirthTime );
    }

    // ------------------------------------------------------------------------
    // BrnDebrisArray::SpawnDebris @ 0x82294DC8
    //
    // The X360 body passes the four vector arguments in v1..v4 and the three scalars in f1..f3,
    // forwards the spawn time to GetNewDebris, and (when a slot is available) writes the packed
    // Vector3Plus lanes through the SIMD scratch-swap idiom the compiler emitted for
    // SetVector3()/SetPlus(). Reproduced here as the equivalent per-lane assignments:
    //   mPositionPlusRotVel = (lPos,             w = lrRotationalVelocity)
    //   mAxisPlusAngle      = (lRotationAxis,    w = mPositionPlusRotVel.w)   [SetPlus<VectorAxisW>]
    //   mVelocityPlusScale  = (lLinearVelocity,  w = lrSizeScale)
    //   mDiffuseColour      = lDiffuseColour * (df, df, df, 1)   df = mpParams->mfDiffuseFactor
    // The bounce count hashes the two scalar spawn params into a seed, takes the fractional part
    // of its square, maps that onto the bounce range and floors it to an integer.
    // ------------------------------------------------------------------------
    void BrnDebrisArray::SpawnDebris(rw::math::vpu::Vector3 lPos,
                                     rw::math::vpu::Vector3 lLinearVelocity,
                                     rw::math::vpu::Vector3 lRotationAxis,
                                     rw::math::vpu::Vector4 lDiffuseColour,
                                     f32 lrRotationalVelocity,
                                     f32 lrSizeScale,
                                     f32 lrSpawnTime)
    {
        BrnDebris* lpNewDebris = GetNewDebris( lrSpawnTime );
        if ( !lpNewDebris )
            return;

        // Position (xyz) + rotational velocity (w).
        lpNewDebris->mPositionPlusRotVel.SetVector3( lPos );
        lpNewDebris->mPositionPlusRotVel.SetPlus( lrRotationalVelocity );

        // Rotation axis (xyz); the angle (w) lane is seeded from the rotational velocity just
        // written -- X360 SetPlus<VectorAxisW>( mPositionPlusRotVel ).
        lpNewDebris->mAxisPlusAngle.SetVector3( lRotationAxis );
        lpNewDebris->mAxisPlusAngle.SetPlus( lpNewDebris->mPositionPlusRotVel.GetPlus() );

        // Linear velocity (xyz) + size scale (w).
        lpNewDebris->mVelocityPlusScale.SetVector3( lLinearVelocity );
        lpNewDebris->mVelocityPlusScale.SetPlus( lrSizeScale );

        // Diffuse colour tinted by the array's diffuse factor: rgb *= mfDiffuseFactor, a *= 1.
        const f32 lfDiffuseFactor = mpParams->mfDiffuseFactor;
        lpNewDebris->mDiffuseColour.SetX(lDiffuseColour.GetX().GetFloat() * lfDiffuseFactor);
        lpNewDebris->mDiffuseColour.SetY(lDiffuseColour.GetY().GetFloat() * lfDiffuseFactor);
        lpNewDebris->mDiffuseColour.SetZ(lDiffuseColour.GetZ().GetFloat() * lfDiffuseFactor);
        lpNewDebris->mDiffuseColour.SetW(lDiffuseColour.GetW().GetFloat() * 1.0f);

        // Pseudo-random bounce count: seed = (rotVel + 2.4679999)*(sizeScale + 1.357); take the
        // fractional part of seed^2, scale onto the bounce range (span 3.0, min 2.5), and floor.
        const f32 lfSeed        = ( lrRotationalVelocity + 2.4679999f ) * ( lrSizeScale + 1.357f );
        const f32 lfSeedSquared = lfSeed * lfSeed;
        const f32 lfFraction    = lfSeedSquared - static_cast<f32>( std::floor( lfSeedSquared ) );
        const f32 lfBounceCount = lfFraction * 3.0f + 2.5f;

        lpNewDebris->muBounceCount =
            static_cast<u8>( static_cast<s32>( std::floor( lfBounceCount ) ) );
    }

    // ARTIST 8229D054..8229D060 reads the fixed-up material's texture name.
    const char* BrnDebrisArray::GetTextureName() const
    {
        return mMeshCollection->GetMaterial().mpTextureName;
    }
}
}

#undef CGS_ARTIST_FILE_BRNDEBRISRENDERER_CPP
