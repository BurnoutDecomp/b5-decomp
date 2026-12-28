#pragma once

// ============================================================================
// GameSource/Effects/Particles/Native/FXBuckets.h
//
// BrnParticle::FXBucketManager -- owns a single contiguous block of fixed-size
// particle buckets (KU_FXBUCKET_SIZE = 8192 bytes each) and threads them into an
// intrusive doubly-linked free list at Construct time. The particle module hands
// out free buckets and recycles them back as effects come and go.
//
// LAYOUT AUTHORITY (X360 ARTIST asm, FXBucketManager::Construct @ 0x8227B178)
// plus the DecFIGS DWARF (FXBuckets.h:363) which names the four members:
//   this[0] @ +0x00 -- mpFreeList        : head of the free-bucket list (== first bucket)
//   this[1] @ +0x04 -- mpData            : base of the bucket block (HeapMalloc result)
//   this[2] @ +0x08 -- muNumFreeBuckets  : free count, seeded to muNumBuckets
//   this[3] @ +0x0C -- muNumBuckets      : total bucket count == totalSize / 8192
//
// Each bucket begins with the FXBucketBase intrusive node:
//   node[0] @ +0x00 -- mpPreviousBucket
//   node[1] @ +0x04 -- mpNextBucket
// (the asm builds the list by walking the block at a fixed 0x2000 stride, wiring
// each node's prev/next and zero-terminating both ends).
//
// X360 pointers are 32-bit; on the 64-bit host they widen, so the absolute byte
// offsets above do NOT hold. The load-bearing facts reproduced are the member
// SET/ORDER and the Construct free-list-build SEQUENCE. Members are pinned BY NAME.
// GROW additively.
//
// HONEST PLACEHOLDER: the per-bucket FXBucket<Particle,N> payload (birth-time table +
// particle array, declared in the DWARF) is not reconstructed in this pass; only the
// FXBucketBase intrusive node and the FXBucketManager bookkeeping are modelled, which
// is the entire surface Construct touches.
// ============================================================================

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h" // CGS_ASSERT_AT (FXBucket template bodies)
#include "rw/math/vpu/types.h"
#include "rw/math/fpu/scalar_operation.h"          // rw::math::fpu::Min<u16> / Max<f32> (GetNewParticle, DWARF call list)

// The header's baked __FILE__ (string 0x82010D58 in ARTIST: the FXBucket asserts at h:178 / :193).
#ifndef CGS_ARTIST_FXBUCKETS_H_FILE   // the debris job spells the path in full
#define CGS_ARTIST_FXBUCKETS_H_FILE "..\\..\\..\\GameSource\\Effects/Particles/Native/FXBuckets.h"
#endif

namespace CgsMemory { class HeapMalloc; }

namespace BrnParticle
{
    // Each particle bucket is exactly 8192 bytes (KU_FXBUCKET_SIZE); the manager
    // carves the HeapMalloc block into this many fixed-stride buckets.
    const u32 KU_FXBUCKET_SIZE = 8192;

    // FXBuckets.h:58 (DWARF) -- the "never yet born" birth-time sentinel every particle
    // slot is seeded with by FXBucket::Clear. == 315360000.0f (10 * 365 * 24 * 3600 s).
    const f32 KF_NUMBER_OF_SECONDS_IN_TEN_YEARS = 315360000.0f;

    // The intrusive doubly-linked-list node every FXBucket starts with. DWARF-attested
    // (FXBuckets.h:73): the two link words plus the shared per-bucket bookkeeping the
    // FXBucket template's Clear/GetNewParticle touch. The manager's list management uses
    // only the first two link words.
    struct FXBucketBase
    {
        FXBucketBase* mpPreviousBucket;             // FXBuckets.h:85 -- node[0] @ +0x00
        FXBucketBase* mpNextBucket;                 // FXBuckets.h:86 -- node[1] @ +0x04
        f32           mfFinalParticleBirthTime;     // FXBuckets.h:88 -- @ +0x08
        u16           mu16NumberOfParticlesInBucket;// FXBuckets.h:89 -- @ +0x0C
        u16           mu16NextPositionInBucket;     // FXBuckets.h:90 -- @ +0x0E
    };

    // ------------------------------------------------------------------------
    // FXBuckets.h:109 (DWARF) -- FXBucket<TParticleType, N>
    //
    // A single fixed-capacity ring of particles laid out inside one 8192-byte bucket:
    // the FXBucketBase node, then a KuMaxNumParticles-entry birth-time table, then the
    // KuMaxNumParticles-entry particle array. KuMaxNumParticles is derived so the whole
    // bucket (base + table + array) fits inside KU_FXBUCKET_SIZE.
    //
    // The members below follow the DWARF declaration (HasFreeParticles :166, GetNewParticle :176,
    // GetNextBucket :200, Isolate :224, InsertBefore :245, RecycleBucket :276, Clear :286) and are
    // generic over TParticleType/N; the BrnSpark element stride (48 bytes = sizeof(alignas(16)
    // BrnSpark)) and table base (+0x280) match the attested displacements exactly. ARTIST keeps
    // one out-of-line copy of Clear (BrnSpark 0x822869C8, BrnDebris 0x82286980) and of GetNewParticle
    // (0x82285460 / 0x82285370) per instantiation, and inlines the list members (HasFreeParticles,
    // GetNextBucket, Isolate, InsertBefore, RecycleBucket) into SparkBank::GetNewSpark 0x82295478.
    // ------------------------------------------------------------------------
    template< class TParticleType, u32 N >
    struct FXBucket : public FXBucketBase
    {
        // FXBuckets.h:311/313/316/320 (DWARF) -- capacity derivation.
        static const u32 KuBucketManagementOverhead   = 16;
        static const u32 KuTotalParticleSizeInBytes   = sizeof(TParticleType) + sizeof(f32);
        static const u32 KuMaxNumParticlesUnAligned   =
            (KU_FXBUCKET_SIZE - KuBucketManagementOverhead) / KuTotalParticleSizeInBytes;
        static const u32 KuMaxNumParticles            = KuMaxNumParticlesUnAligned & ~1u;

        f32           maParticleBirthTimes[KuMaxNumParticles]; // FXBuckets.h:326 -- @ +0x10
        TParticleType maParticleData[KuMaxNumParticles];       // FXBuckets.h:329 -- @ +0x280

        // ARTIST 0x82920394 (line 116): the birth time of one particle, which the spark job reads.
        f32 GetParticleBirthTime( u8 luParticle ) const
        {
            CGS_ASSERT_AT( luParticle < KuMaxNumParticles, "luParticle < KuMaxNumParticles", CGS_ARTIST_FXBUCKETS_H_FILE, 116 );
            return maParticleBirthTimes[luParticle];
        }

        // DWARF FXBuckets.h:121. ARTIST 0x8228B39C (line 123).
        const rw::math::vpu::Vector4* GetParticleBirthTimesAsArrayOfVector4() const
        {
            CGS_ASSERT_AT( ( ( (uint32_t)maParticleBirthTimes ) & 15 ) == 0, "( ( (uint32_t)maParticleBirthTimes ) & 15 ) == 0",
                           CGS_ARTIST_FXBUCKETS_H_FILE, 123 );
            return reinterpret_cast<const rw::math::vpu::Vector4*>( maParticleBirthTimes );
        }

        // DWARF FXBuckets.h:131. ARTIST 0x8228B460..0x8228B4E4 (line 133): the index is a byte.
        const TParticleType& GetParticleData( u8 luParticle ) const
        {
            CGS_ASSERT_AT( luParticle < KuMaxNumParticles, "luParticle < KuMaxNumParticles", CGS_ARTIST_FXBUCKETS_H_FILE, 133 );
            return maParticleData[luParticle];
        }

        // DWARF FXBuckets.h:150. ARTIST 0x8228B370..0x8228B398 (line 152).
        // The writable twin of the debris job, ARTIST 0x82C08378.
        TParticleType& GetParticleData( u8 luParticle )
        {
            CGS_ASSERT_AT( luParticle < KuMaxNumParticles, "luParticle < KuMaxNumParticles", CGS_ARTIST_FXBUCKETS_H_FILE, 143 );
            return maParticleData[luParticle];
        }

        u16 NumParticlesInBucket() const
        {
            CGS_ASSERT_AT( mu16NumberOfParticlesInBucket <= KuMaxNumParticles, "mu16NumberOfParticlesInBucket <= KuMaxNumParticles",
                           CGS_ARTIST_FXBUCKETS_H_FILE, 152 );
            return mu16NumberOfParticlesInBucket;
        }

        // FXBuckets.h:166 -- room left in this bucket (the ARTIST test is `lhz 0xE ; cmplwi 0x9C`).
        bool HasFreeParticles() const
        {
            return mu16NextPositionInBucket < KuMaxNumParticles;
        }

        // FXBuckets.h:176 -- claim the next particle slot: record its birth time, advance
        // the next-position and (clamped) live count, fold the birth time into the running
        // final-birth-time maximum (fpu::Max<float>, `fsubs ; fsel`), and return the slot's
        // particle. The two asserts bake FXBuckets.h:178 and :193 (0x82285460 / 0x82285370:
        // `li r5,0xB2` / `li r5,0xC1`, file string 0x82010D58); DWARF lists the one local
        // lu16NewParticlePosition (:181) and the inlined fpu::Min<uint16_t> / Max<float>.
        TParticleType* GetNewParticle( f32 lfBirthTime )
        {
            CGS_ASSERT_AT( mu16NextPositionInBucket < KuMaxNumParticles,
                           "mu16NextPositionInBucket < KuMaxNumParticles",
                           CGS_ARTIST_FXBUCKETS_H_FILE, 178 );

            const u16 lu16NewParticlePosition = mu16NextPositionInBucket++;
            mu16NumberOfParticlesInBucket =
                rw::math::fpu::Min<u16>( static_cast<u16>( mu16NumberOfParticlesInBucket + 1 ),
                                         static_cast<u16>( KuMaxNumParticles ) );
            maParticleBirthTimes[lu16NewParticlePosition] = lfBirthTime;
            mfFinalParticleBirthTime = rw::math::fpu::Max<f32>( mfFinalParticleBirthTime, lfBirthTime );

            CGS_ASSERT_AT( ( reinterpret_cast<u8*>( &maParticleData[lu16NewParticlePosition] ) + sizeof( TParticleType ) )
                               <= ( reinterpret_cast<u8*>( this ) + KU_FXBUCKET_SIZE ),
                           "( reinterpret_cast<uint8_t*>( &maParticleData[lu16NewParticlePosition] ) + sizeof(_TParticleType) ) <= ( reinterpret_cast<uint8_t*>( this ) + KU_FXBUCKET_SIZE )",
                           CGS_ARTIST_FXBUCKETS_H_FILE, 193 );
            return &maParticleData[lu16NewParticlePosition];
        }

        // FXBuckets.h:200 -- the next bucket of the intrusive list (the accessor's value is tested
        // directly by its callers: SparkBank::GetNewSpark's tail walk compares it with `cmpwi`).
        FXBucket* GetNextBucket()
        {
            return static_cast<FXBucket*>( mpNextBucket );
        }

        // DWARF FXBuckets.h:208.
        const FXBucket* GetNextBucket() const
        {
            return static_cast<const FXBucket*>( mpNextBucket );
        }

        // FXBuckets.h:224 -- unlink this bucket from its neighbours and clear its own links
        // (ARTIST 0x82295554..0x82295584: previous->next, next->previous, then next = 0, previous = 0).
        void Isolate()
        {
            if ( mpPreviousBucket )
                mpPreviousBucket->mpNextBucket = mpNextBucket;
            if ( mpNextBucket )
                mpNextBucket->mpPreviousBucket = mpPreviousBucket;
            mpNextBucket = 0;
            mpPreviousBucket = 0;
        }

        // FXBuckets.h:245 -- link this bucket in front of lpBucket (ARTIST 0x822954D0..0x822954F4).
        void InsertBefore( FXBucket* const lpBucket )
        {
            mpNextBucket = lpBucket;
            if ( lpBucket )
            {
                mpPreviousBucket = lpBucket->mpPreviousBucket;
                if ( mpPreviousBucket )
                    mpPreviousBucket->mpNextBucket = this;
                lpBucket->mpPreviousBucket = this;
            }
            else
            {
                mpPreviousBucket = 0;
            }
        }

        // FXBuckets.h:276 -- rewind the write cursor only (the live count and the final birth time
        // keep their values; ARTIST 0x822955BC `sth 0, 0xE`).
        void RecycleBucket()
        {
            mu16NextPositionInBucket = 0;
        }

        // FXBuckets.h:286 -- reset the bucket: seed every birth-time slot to the ten-year
        // sentinel and zero the live/next counters and final-birth-time accumulator.
        // ARTIST Clear (BrnSpark 0x822869C8) loops a u16 (DWARF lu16ParticleLoop :292) and is
        // called, not inlined, by AllocateBucket.
        void Clear()
        {
            for ( u16 lu16ParticleLoop = 0; lu16ParticleLoop < KuMaxNumParticles; lu16ParticleLoop++ )
            {
                maParticleBirthTimes[lu16ParticleLoop] = KF_NUMBER_OF_SECONDS_IN_TEN_YEARS;
            }
            mu16NumberOfParticlesInBucket = 0;
            mu16NextPositionInBucket      = 0;
            mfFinalParticleBirthTime      = 0.0f;
        }
    };

    // Manages the bucket block and the free list threaded through it.
    struct FXBucketManager
    {
        FXBucketBase* mpFreeList;   // this[0] @ +0x00
        u8*           mpData;       // this[1] @ +0x04
        u32           muNumFreeBuckets; // this[2] @ +0x08
        u32           muNumBuckets;     // this[3] @ +0x0C

        // X360 FXBucketManager::Construct @ 0x8227B178: allocate the block, then thread
        // every 8192-byte bucket into the free list (prev/next wired, both ends nulled),
        // and seed the free/total counts to the bucket count.
        void Construct(CgsMemory::HeapMalloc* lpHeapMalloc, u32 luTotalSize);

        // X360 FXBucketManager::AllocateBucket<TBucket> @ 0x8228E3F0 (FXBucket<BrnDebris,32>)
        // and @ 0x8228E470 (FXBucket<BrnSpark,4>): pop the head bucket off the intrusive free
        // list, unlink it, Clear() its particle payload, drop the free count and hand it back.
        // Returns NULL when the pool is exhausted. TBucket is the concrete FXBucket<T,N>; the
        // asm dispatches to that instantiation's Clear(). Reconstructed store-for-store:
        //
        //   v2 = mpFreeList; if (!mpFreeList) return 0;      ; bail on empty pool
        //   v3 = mpFreeList;                                 ; v3 == v2 (the popped head)
        //   mpFreeList = v2->mpNextBucket;                   ; advance the head (*a1 = v2[1])
        //   v2->mpNextBucket = 0;                            ; null the popped bucket's next
        //   if (mpFreeList) mpFreeList->mpPreviousBucket = 0;; new head has no prev (**a1 = 0)
        //   ((TBucket*)v2)->Clear();                         ; reset the payload
        //   --muNumFreeBuckets;                              ; --a1[2]
        //   return v3;
        // DWARF FXBuckets.h:374 / local lpFreeBucket :380 (an inner scope). ARTIST's null case is its own `li r3,0`
        // block after the body (0x8228E4D4), and Clear stays an out-of-line call (0x822869C8 / 0x82286980).
        template< class TBucket >
        TBucket* AllocateBucket()
        {
            if ( mpFreeList )
            {
                TBucket* lpFreeBucket = static_cast<TBucket*>( mpFreeList );
                mpFreeList = mpFreeList->mpNextBucket;
                lpFreeBucket->mpNextBucket = NULL;
                if ( mpFreeList )
                    mpFreeList->mpPreviousBucket = NULL;

                lpFreeBucket->Clear();
                --muNumFreeBuckets;
                return lpFreeBucket;
            }
            return NULL;
        }

        // FXBuckets.h:409 (DecFIGS). ARTIST ClearAllBuckets inlines this at 0x8227E3F0.
        void FreeBucket(FXBucketBase* lpBucket)
        {
            if (lpBucket->mpPreviousBucket)
                lpBucket->mpPreviousBucket->mpNextBucket = lpBucket->mpNextBucket;
            if (lpBucket->mpNextBucket)
                lpBucket->mpNextBucket->mpPreviousBucket = lpBucket->mpPreviousBucket;

            lpBucket->mpNextBucket = mpFreeList;
            if (mpFreeList)
                mpFreeList->mpPreviousBucket = lpBucket;
            mpFreeList = lpBucket;
            lpBucket->mpPreviousBucket = 0;
            ++muNumFreeBuckets;
        }
    };
}
