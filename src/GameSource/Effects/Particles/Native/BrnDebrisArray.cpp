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

    // BrnDebrisArray::ClearAllBuckets @ 0x8227E3D0 is header-inline now (BrnDebrisArray.h, DWARF h:126).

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

    // ARTIST 8229D054..8229D060 reads the fixed-up material's texture name.
    const char* BrnDebrisArray::GetTextureName() const
    {
        return mMeshCollection->GetMaterial().mpTextureName;
    }
}
}

#undef CGS_ARTIST_FILE_BRNDEBRISRENDERER_CPP
