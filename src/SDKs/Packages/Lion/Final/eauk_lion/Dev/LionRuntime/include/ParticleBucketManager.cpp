// ============================================================================
// ParticleBucketManager.cpp -- cParticleBucketManager runtime bodies.
//
// Vendor code (eauk_lion), reconstructed store-for-store from the X360 ARTIST asm:
//   0x82912E00 cParticleBucketManager::AppInit
//   0x82909600 cParticleBucketManager::AppDeInit
//   0x829145A0 cParticleBucketManager::AllocateBucket
//   0x82913050 cParticleBucketManager::BucketAlloc
//   0x8290F378 cParticleBucketManager::Free
//   0x8290CDD8 cParticleBucketManager::VectorBucketAlloc
// against the DecFIGS DWARF layout in ParticleBucketManager.h. Members are addressed
// by name; the free/used lists thread through each bucket's mpManagerNext.
//
// MatrixBucketAlloc (heavyweight side-pool twin of VectorBucketAlloc) and
// cParticleEmitter::BucketRemove are external to this TU -- declared in their homes and
// linked from their own TUs.
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleBucketManager.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"

namespace
{
// The X360 build tags every Lion allocation with a (line, file, name) TagValuePair chain.
// The file hint is __FILE__ (ARTIST: "d:\p4\b5_main\burnout\main\code\sdks\packages\lion\final\eauk_lion\dev\lionruntime\include/ParticleBucketManager.cpp",
// Lion_Unity's include form).
#if defined(CGS_MATCH_ASSERT_LOCATIONS) && CGS_MATCH_ASSERT_LOCATIONS
const char* const KPC_BUCKET_ALLOCATION_FILE =
    "d:\\p4\\b5_main\\burnout\\main\\code\\sdks\\packages\\lion\\final\\eauk_lion\\dev\\lionruntime\\include/ParticleBucketManager.cpp";
#else
const char* const KPC_BUCKET_ALLOCATION_FILE = __FILE__;
#endif
const char* const KPC_TAG_NAME_BUCKETS  = "Lion::Buckets::";
const char* const KPC_TAG_NAME_MATRICES = "Lion::Matrices::";
const char* const KPC_TAG_NAME_VECBITS  = "Lion::VectorBucketActiveBits::";

// Source lines the X360 build stamps onto each allocation (the tag-6 values 0x25/0x26/0x3C).
const s32 KI_LINE_BUCKETS  = 37;
const s32 KI_LINE_MATRICES = 38;
const s32 KI_LINE_VECBITS  = 60;

// Per-particle side-array element count and the derived byte strides of the shared pool.
// cVector / cMatrix are pointer-free float records, so these equal the X360 strides.
const u32 KU_VECTOR_BUCKET_STRIDE = 16u * sizeof(cVector);   // 256 bytes
const u32 KU_MATRIX_BUCKET_STRIDE = 16u * sizeof(cMatrix);   // 1024 bytes

// Byte-stride pins: the shift/mask arithmetic below bakes 256 (<<8) and 1024 (>>10).
static void _AssertStrides()
{
    CGS_STATIC_ASSERT((KU_VECTOR_BUCKET_STRIDE == 256), "vector bucket stride == 256 (16 * cVector)");
    CGS_STATIC_ASSERT((KU_MATRIX_BUCKET_STRIDE == 1024), "matrix bucket stride == 1024 (16 * cMatrix)");
}
}  // namespace

// cParticleBucketManager::AppInit @ 0x82912E00
void cParticleBucketManager::AppInit(EA::Allocator::ITaggedAllocator* apAllocator,
                                     u32 auBucketCount, u32 auMatrixBucketCount)
{
    mpAllocator        = apAllocator;
    mMatrixBucketCount = auMatrixBucketCount;
    mBucketCount       = auBucketCount;

    // The bucket array (stride == sizeof(cParticleBucket); X360 mulli by 0xE70).
    mpBuckets = static_cast<cParticleBucket*>(mpAllocator->Alloc(
        static_cast<size_t>(mBucketCount) * sizeof(cParticleBucket),
        EA::TagValuePair(KU_TAG_NAME, static_cast<const void*>(KPC_TAG_NAME_BUCKETS)) +
        EA::TagValuePair(KU_TAG_FILE, static_cast<const void*>(KPC_BUCKET_ALLOCATION_FILE)) +
        EA::TagValuePair(KU_TAG_LINE, KI_LINE_BUCKETS)));

    // The shared side-data pool (sized for mMatrixBucketCount matrix buckets == 1024B each;
    // VectorBucketAlloc re-carves it as 4x that many 256B vector buckets).
    mpMatrices = static_cast<cMatrix*>(mpAllocator->Alloc(
        static_cast<size_t>(mMatrixBucketCount) * KU_MATRIX_BUCKET_STRIDE,
        EA::TagValuePair(KU_TAG_NAME, static_cast<const void*>(KPC_TAG_NAME_MATRICES)) +
        EA::TagValuePair(KU_TAG_FILE, static_cast<const void*>(KPC_BUCKET_ALLOCATION_FILE)) +
        EA::TagValuePair(KU_TAG_LINE, KI_LINE_MATRICES)));

    mpFree = 0;
    mpUsed = 0;

    for (u32 i = 0; i < mBucketCount; ++i)
    {
        mpBuckets[i].Init();
        mpBuckets[i].SetMatrices(0);
    }

    // AppInit requires a positive bucket count. ARTIST 0x82912F64 threads count minus one links.
    for (u32 i = 0; i < mBucketCount - 1; ++i)
        mpBuckets[i].SetpManagerNext(&mpBuckets[i + 1]);

    // Occupancy bitmap: one bit per vector bucket (mVectorBucketCount == 4x matrices).
    mVectorBucketCount = 4u * mMatrixBucketCount;
    mVectorChunkCount  = (mVectorBucketCount + 31u) >> 5;

    mpVectorBucketActiveBits = static_cast<u32*>(mpAllocator->Alloc(
        static_cast<size_t>(mVectorChunkCount) * sizeof(u32),
        EA::TagValuePair(KU_TAG_NAME, static_cast<const void*>(KPC_TAG_NAME_VECBITS)) +
        EA::TagValuePair(KU_TAG_FILE, static_cast<const void*>(KPC_BUCKET_ALLOCATION_FILE)) +
        EA::TagValuePair(KU_TAG_LINE, KI_LINE_VECBITS)));

    for (u32 lIndex = 0; lIndex < mVectorChunkCount; ++lIndex)
    {
        mpVectorBucketActiveBits[lIndex] = 0;
    }

    mpFree = mpBuckets;
}

// cParticleBucketManager::AppDeInit @ 0x82909600
void cParticleBucketManager::AppDeInit()
{
    mpAllocator->Free(mpVectorBucketActiveBits, 0);
    mpVectorBucketActiveBits = 0;

    mpAllocator->Free(mpBuckets, 0);
    mpBuckets = 0;

    mpAllocator->Free(mpMatrices, 0);
    mpMatrices = 0;
}

// cParticleBucketManager::BucketAlloc @ 0x82913050
// DWARF ParticleBucketManager.cpp:166..:221 (BucketAlloc(const U32 aPriority, const cTime& aTime)): locals lpBuck (:168),
// lpOldBuck (:169), lDiff (:170), lDiffMax (:171) and three list-removal scopes lpItem / lppLast (:178, :192, :216);
// calls GetpManagerNext and cTime::GetTimeDiff. The PS3 line sequence (0xD303D8) has the free-list pop at :175..:178,
// the used-list scan at :183..:210 (the idle bucket is freed and re-linked at :189..:192, the furthest-birth one at
// :213..:217). The removal is the idiom of Free's walk: ARTIST 0x82913070 (no head test, the head is known non-null),
// 0x82913144 and 0x82913184 (head test, walk through the previous link, separate test after the loop). ARTIST sets
// lpOldBuck / lDiffMax only on the used-list path (0x829130DC..0x829130E4), tests `lDiff > lDiffMax` (cmpw r11,r10 at
// 0x82913114), assigns lpOldBuck before lDiffMax (0x8291311C / 0x82913120), returns the pointer straight from the
// free-list path and returns lpOldBuck (0x8291321C) from the eviction path.
cParticleBucket* cParticleBucketManager::BucketAlloc(u32 aPriority, const cTime& aTime)
{
    cParticleBucket* lpBuck;
    cParticleBucket* lpOldBuck;
    s32 lDiff;
    s32 lDiffMax;

    lpBuck = mpFree;
    if (lpBuck)
    {
        cParticleBucket* lpItem;
        cParticleBucket** lppLast;
        for (lppLast = &mpFree; (lpItem = *lppLast) != 0; lppLast = &lpItem->GetpManagerNext())
        {
            if (lpItem == lpBuck)
            {
                break;
            }
        }
        if (lpItem)
        {
            *lppLast = lpItem->GetpManagerNext();
            lpItem->GetpManagerNext() = 0;
        }
        lpBuck->GetpManagerNext() = mpUsed;
        mpUsed = lpBuck;
        return lpBuck;
    }
    else
    {
        lpBuck = mpUsed;
        lpOldBuck = 0;
        lDiffMax = 0;
        while (lpBuck)
        {
            if (lpBuck->mActiveBits == 0)
            {
                Free(lpBuck);
                if (mpFree != 0)
                {
                    cParticleBucket* lpItem;
                    cParticleBucket** lppLast;
                    for (lppLast = &mpFree; (lpItem = *lppLast) != 0; lppLast = &lpItem->GetpManagerNext())
                    {
                        if (lpItem == lpBuck)
                        {
                            break;
                        }
                    }
                    if (lpItem)
                    {
                        *lppLast = lpItem->GetpManagerNext();
                        lpItem->GetpManagerNext() = 0;
                    }
                }
                lpBuck->GetpManagerNext() = mpUsed;
                mpUsed = lpBuck;
                return lpBuck;
            }

            lDiff = aTime.GetTimeDiff(lpBuck->mLatestBirthTime);
            if (lDiff < 0)
            {
                lDiff = -lDiff;
            }
            if (lDiff > lDiffMax)
            {
                lpOldBuck = lpBuck;
                lDiffMax = lDiff;
            }

            lpBuck = lpBuck->GetpManagerNext();
        }

        if (lpOldBuck)
        {
            Free(lpOldBuck);
            if (mpFree != 0)
            {
                cParticleBucket* lpItem;
                cParticleBucket** lppLast;
                for (lppLast = &mpFree; (lpItem = *lppLast) != 0; lppLast = &lpItem->GetpManagerNext())
                {
                    if (lpItem == lpOldBuck)
                    {
                        break;
                    }
                }
                if (lpItem)
                {
                    *lppLast = lpItem->GetpManagerNext();
                    lpItem->GetpManagerNext() = 0;
                }
            }
            lpOldBuck->GetpManagerNext() = mpUsed;
            mpUsed = lpOldBuck;
        }
    }
    return lpOldBuck;
}

// cParticleBucketManager::AllocateBucket @ 0x829145A0
cParticleBucket* cParticleBucketManager::AllocateBucket(u32 auCount, const cTime& arTime,
                                                        cParticleDescriptor::BucketType aeType)
{
    cParticleBucket* lpBucket = BucketAlloc(auCount, arTime);
    if (lpBucket)
    {
        switch (aeType)
        {
            case cParticleDescriptor::E_BUCKET_LIGHT:
                lpBucket->mpMatrices = 0;
                lpBucket->mpVectors = VectorBucketAlloc();
                break;

            case cParticleDescriptor::E_BUCKET_HEAVY:
                lpBucket->mpMatrices = MatrixBucketAlloc();
                lpBucket->mpVectors = 0;
                break;

            default:
                lpBucket->mpMatrices = 0;
                lpBucket->mpVectors = 0;
                break;
        }

        lpBucket->mnNextParticlePositionToFill = 0;
        lpBucket->mActiveBits = 0;
    }
    return lpBucket;
}

// cParticleBucketManager::Free @ 0x8290F378
void cParticleBucketManager::Free(cParticleBucket* pBucket)
{
    // DWARF ParticleBucketManager.cpp:230..:257 (SDKs/.../ParticleBucketManager.cpp dump): locals p_emitter (:246) and
    // lpItem / lppLast (:254); calls GetMatrices / SetMatrices / SetVectorArray / GetEmitter / GetpManagerNext.
    if (pBucket)
    {
        if (pBucket->GetMatrices())
        {
            MatrixBucketFree(pBucket->GetMatrices());
            pBucket->SetMatrices(0);
        }

        if (pBucket->GetVectorArray())
        {
            VectorBucketFree(pBucket->GetVectorArray());
            pBucket->SetVectorArray(0);
        }

        cParticleEmitter* p_emitter = pBucket->GetEmitter();
        if (p_emitter)
        {
            p_emitter->BucketRemove(pBucket);
        }

        // Unlink from the used list, then push onto the head of the free list. The walk is the scope
        // DWARF lists at ParticleBucketManager.cpp:254 (lpItem, lppLast; GetpManagerNext returns the link
        // by reference): the list is tested once, then walked through the previous link
        // (ARTIST 0x8290F428..0x8290F43C), as cParticleEmitterManager::UnRegister's walk is.
        if (mpUsed != 0)
        {
            cParticleBucket* lpItem;
            cParticleBucket** lppLast;
            for (lppLast = &mpUsed; (lpItem = *lppLast) != 0; lppLast = &lpItem->GetpManagerNext())
            {
                if (lpItem == pBucket)
                {
                    break;
                }
            }
            if (lpItem)
            {
                *lppLast = lpItem->GetpManagerNext();
                lpItem->GetpManagerNext() = 0;
            }
        }

        pBucket->GetpManagerNext() = mpFree;
        mpFree = pBucket;
    }
}

// cParticleBucketManager::MatrixBucketFree (DWARF ParticleBucketManager.cpp:576, local lOffset): clear the matrix
// bucket's nibble in the shared occupancy map. ARTIST expands it inside Free (0x8290F3A0..0x8290F3C8).
void cParticleBucketManager::MatrixBucketFree(cMatrix* apMats)
{
    u32 lOffset = static_cast<u32>(reinterpret_cast<u8*>(apMats) - reinterpret_cast<u8*>(mpMatrices));
    SetMatrixBucketActiveBit(lOffset / KU_MATRIX_BUCKET_STRIDE, 0);
}

// cParticleBucketManager::VectorBucketFree (DWARF ParticleBucketManager.cpp:629, local lOffset): clear the vector
// bucket's bit in the shared occupancy map (ARTIST 0x8290F3E0..0x8290F408).
void cParticleBucketManager::VectorBucketFree(cVector* apVecs)
{
    u32 lOffset = static_cast<u32>(reinterpret_cast<u8*>(apVecs) - reinterpret_cast<u8*>(mpMatrices));
    SetVectorBucketActiveBit(lOffset / KU_VECTOR_BUCKET_STRIDE, 0);
}

// DWARF ParticleBucketManager.cpp:662, local lMask.
void cParticleBucketManager::SetVectorBucketActiveBit(u32 aIndex, u32 aBit)
{
    u32 lMask = 1u << (31u - (aIndex & 0x1Fu));
    if (aBit)
    {
        mpVectorBucketActiveBits[aIndex >> 5] |= lMask;
    }
    else
    {
        mpVectorBucketActiveBits[aIndex >> 5] &= ~lMask;
    }
}

// A matrix bucket owns a nibble (four vector slots) of the map (ARTIST 0x8290F3A0..0x8290F3C8: 0xF0000000 >> ((i & 7) * 4)).
void cParticleBucketManager::SetMatrixBucketActiveBit(u32 aIndex, u32 aBit)
{
    if (aBit)
    {
        mpVectorBucketActiveBits[aIndex >> 3] |= 0xF0000000u >> ((aIndex & 7u) * 4u);
    }
    else
    {
        mpVectorBucketActiveBits[aIndex >> 3] &= ~(0xF0000000u >> ((aIndex & 7u) * 4u));
    }
}

// cParticleBucketManager::VectorBucketAlloc @ 0x8290CDD8
cVector* cParticleBucketManager::VectorBucketAlloc()
{
    // DWARF ParticleBucketManager.cpp:594: locals i (:597), lpVecs (:599) and, in the claim scope, lpBase (:611); calls
    // GetVectorBucketActiveBit (:80 in the header) and SetVectorBucketActiveBit, both expanded (PS3 0xD20580: the walk
    // runs while i != 0 && lpVecs == 0, counting i down before each bit test).
    u32 i = mVectorBucketCount;
    cVector* lpVecs = 0;
    while (i != 0 && lpVecs == 0)
    {
        --i;
        if (GetVectorBucketActiveBit(i) == 0)
        {
            // The pool pointer is DWARF's cMatrix* mpMatrices (h:96) and the claim scope's lpBase is a U8* (cpp:611):
            // the byte base is the cast of the matrix pool (ARTIST 0x8290CE2C loads +0x20 once).
            u8* lpBase = reinterpret_cast<u8*>(mpMatrices);
            // lpVecs is DWARF's cVector* (cpp:599); a vector bucket is KU_VECTOR_BUCKET_STRIDE bytes (ARTIST 0x8290CDEC: i << 8).
            lpVecs = reinterpret_cast<cVector*>(lpBase + i * KU_VECTOR_BUCKET_STRIDE);
            SetVectorBucketActiveBit(i, 1);
        }
    }

    return lpVecs;
}

// DWARF ParticleBucketManager.h:80 / .cpp:647, no locals: the occupancy bit of one vector bucket (ARTIST 0x8290CE0C..0x8290CE20).
u32 cParticleBucketManager::GetVectorBucketActiveBit(u32 aIndex) const
{
    return mpVectorBucketActiveBits[aIndex >> 5] & (1u << (31u - (aIndex & 0x1Fu)));
}

// ------------------------------------------------------------------------------------------------
// cParticleBucketManager::Instance (DWARF ParticleBucketManager.h:36)
//
// NO STANDALONE X360 BODY -- inlined at every call site, which is why cParticleSystem::AppInit
// @0x82913810 and AppDeInit @0x82911DF0 both pass the literal `&unk_831238C0` as `this`.
//
// A file-scope object, NOT a function-local static: the console has no magic-static guard word
// beside it (the neighbouring .bss is the emitter-manager singleton at 0x831238E8, 0x2C bytes
// later), and adding one would give first use an ordering the console does not have.
// ------------------------------------------------------------------------------------------------
namespace
{
    cParticleBucketManager gBucketManagerSingleton;   // X360 unk_831238C0
}

cParticleBucketManager& cParticleBucketManager::Instance()
{
    return gBucketManagerSingleton;
}

// ------------------------------------------------------------------------------------------------
// cParticleBucketManager::MatrixBucketAlloc @0x8290CD60
//
// AN EXPORT-SET HOLE: IDA names it in AllocateBucket's xrefs and emits no JSON for it, so it has
// no ledger row, no pseudocode and no dossier. Disassembled out of the packed .i64
// (tools/re/ppcdis.py); 30 instructions, and it is the 1024-byte twin of VectorBucketAlloc above.
//
//     8290CD6C  r11 = mMatrixBucketCount (+4) ; cmplwi / blelr -- unsigned zero check
//     8290CD88  r9  = (i << 2) & 0x1C          rlwinm r9, r6, 2, 27, 29
//     8290CD90  r11 = (i >> 1) & 0x3FFFFFFC    rlwinm r11, r6, 31, 1, 29   == (i >> 3) * 4
//     8290CD94  r8  = 0xF0000000 >>> r9        srw    -- a FOUR-BIT mask, 8 nibbles per word
//     8290CD98  r9  = bits[i >> 3] & r8
//     8290CDAC  r3  = mpMatrices + i * 0x400   (the byte cursor r5, stepped at 8290CDC8)
//     8290CDBC  bits[i >> 3] |= r8
//
// ⭐ FOUR BITS PER MATRIX BUCKET, ONE PER VECTOR BUCKET, IN THE SAME BITMAP. That is not two
// allocators sharing a name -- it is one pool with two granularities, which this class's header
// already states: the side pool is sized as mMatrixBucketCount * 1024, and one matrix bucket is
// exactly four 256-byte vector buckets, so a matrix claim sets the NIBBLE its four vector
// siblings would each set a bit of. The nibble arithmetic here and the bit arithmetic in
// VectorBucketAlloc index the same words; that is what keeps the two from handing out
// overlapping storage.
//
// ⚠ IT WALKS FORWARD WHERE VectorBucketAlloc WALKS BACKWARD (i from 0 up, against
// mVectorBucketCount down to 0). Both are transcribed as the console has them: the direction
// decides which slot a mixed workload gets, and "tidying" them to match would be a behaviour
// change dressed as symmetry.
//
cMatrix* cParticleBucketManager::MatrixBucketAlloc()
{
    cMatrix* lpResult = 0;
    u32 luIndex = 0;
    // DecFIGS declares an unsigned index. ARTIST 0x8290CD70 and 0x8290CDCC
    // use unsigned bounds before entering the loop and after each claim attempt.
    if (mMatrixBucketCount <= luIndex)
    {
        return lpResult;
    }

    u32 luByteOffset = 0;
    do
    {
        if (lpResult)
        {
            return lpResult;
        }

        const u32 luNibble = 0xF0000000u >> ((luIndex << 2) & 0x1Cu);
        const u32 luWord = luIndex >> 3;
        if ((mpVectorBucketActiveBits[luWord] & luNibble) == 0)
        {
            u8* lpBase = reinterpret_cast<u8*>(mpMatrices);
            lpResult = reinterpret_cast<cMatrix*>(lpBase + luByteOffset);
            mpVectorBucketActiveBits[luWord] = luNibble | mpVectorBucketActiveBits[luWord];
        }
        ++luIndex;
        luByteOffset += KU_MATRIX_BUCKET_STRIDE;
    }
    while (luIndex < mMatrixBucketCount);
    return lpResult;
}
