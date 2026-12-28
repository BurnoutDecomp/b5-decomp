#pragma once

// CgsSceneManager::CgsCollision collision-query RESULT containers.
//
//   CollisionResultList  — the broad-phase result list a tester job fills; carries a
//                          16-bit live-result count (munNumResults) the job sets.
//   PrimitiveTestResult  — one narrow-phase primitive-vs-primitive test outcome: four
//                          16-byte (vec4) lanes whose finiteness + magnitude the
//                          collision jobs validate before consuming the contact.
//
// Both live in the CgsSceneManager::CgsCollision namespace (DWARF assert home path
// CgsSceneManagerTypes.h, mirrored alongside the other CgsCollision primitives —
// see CgsTriangleList.h). Layouts are taken store-for-store from the X360 asm; only
// the fields the recovered functions observe are named, the rest of each (large)
// aggregate is preserved as reserved span so sizeof/offsets stay console-faithful.

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3 / Vector3Plus / Vector4 (rw::math::vpu, 16-byte lanes)
#include "rw/math/vpu/vector3_operation.h"   // IsValid / IsZero
#include "GameShared/GameClasses/Geometric/Intersection/CgsPolygonSoupTests.h"   // CgsGeometric::IntersectLinePolygonSoupResult
#include "GameShared/GameClasses/Core/CgsAssert.h"                                // CGS_ASSERT_AT (GetLineTestResult's header assert)

// GetLineTestResult's assert is a header line (CgsCollisionResultList.h:143): ARTIST 0x828A9EF8 loads this spelling (string 0x8208FC70).
#ifndef CGS_ARTIST_CGSCOLLISIONRESULTLIST_HEADER
#define CGS_ARTIST_CGSCOLLISIONRESULTLIST_HEADER "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\collision\\contactgenerator\\CgsCollisionResultList.h"
#endif

namespace CgsSceneManager
{
namespace CgsCollision
{
    // DWARF CgsCollisionResult.h:35: the line-test record is the polygon-soup kernel's result.
    // DWARF CgsCollisionResultList.h:39: the size of one result, by result type (primitive test, line test, custom). ARTIST 0x8208F774.
    const s32 KAI_RESULT_TYPE_MEMORY_SIZE[3] = { 80, 112, 0 };
    // PLACEHOLDER, not original code. ARTIST keeps this constant at 0x82001964 (and 0x8200DBA4, 0x82014470, 0x82020D3C,
    // 0x82029DB4, 0x82035084, 0x8203B91C, 0x8204B960, 0x82054F00, 0x8205A8FC, 0x8205DD0C, 0x82063B4C, 0x820654F4, 0x8206F39C,
    // 0x8207AB40, 0x8207C5E8, 0x820855E4, 0x82087230, 0x8208C314, 0x8208F774, 0x8209DA1C, 0x8209FD64, 0x820A38B4, 0x820AA32C,
    // 0x820BA4AC, 0x820C0DE0, 0x820C3DC4, 0x820C8EAC, 0x820CA3AC, 0x820CD9F4, 0x820DA7FC, 0x820F270C, 0x820F7700, 0x820FF318,
    // 0x820FF5AC, 0x8210160C, 0x821016C4) although nothing in it reads it through this header; a function of this header must have
    // named it, and no build shows which. This one only keeps the word in place and is never called. DWARF declares
    // GetMaxResultsDataSize (CgsCollisionResultList.h:91) and GetUsedResultsDataSize (:95), the likely readers; no build has a
    // compiled copy, so they have no body here.
    inline s32 PlaceholderReader_KAI_RESULT_TYPE_MEMORY_SIZE(s32 liType) { return KAI_RESULT_TYPE_MEMORY_SIZE[liType]; }

    typedef CgsGeometric::IntersectLinePolygonSoupResult LineTestResult;

    // -------------------------------------------------------------------------
    // CollisionResultList
    //
    // The result list a broad-phase tester job (PolygonSoupTesterJob) writes its
    // hits into. Two accessors are recovered:
    //
    //   SetNumResults @ 0x8280FFE8:  sth r4, 0xC(r3) ; blr
    //       → `this->mu16NumResults = (u16)liNumResults; return this;`. A halfword
    //         store → the count field is 16-bit at offset 0xC.
    //   GetResult     @ 0x828A9EF8:  lwz r10, 0(r31) ; mulli r11, r30, 0x70
    //                                add r3, r11, r10
    //       → `return &mpResults[index];`. Offset 0 is therefore the results-buffer
    //         base pointer (mpResults). Note: host pointer width differs from the
    //         X360's 4-byte pointer, so the PC layout widens mpResults — semantic
    //         parity by named member, not byte offsets.
    //
    // ⭐ 2026-08-14 (walls leg 1): the "8 reserved bytes between pointer and count" are
    // RETIRED — the DecFIGS DWARF (CgsCollisionResultList.h:163-169) names every field, and
    // BaseCollisionGenerator::PrepareNewPrimitiveTestResultsList @0x82810798 writes all six
    // in one burst (stw/stw/sth/sth/sth/stb at +0/+4/+8/+A/+C/+E):
    //     mpResults(mpaResults) / mu32UserTagA / mu16UserTagB / mu16MaxNumResults /
    //     mu16NumResults / meResultType.
    // The collide-stream drivers pass the BRIDGE'S custom-queue index through UserTagA
    // (`li 5` race-world / `li 9` traffic-world / 7/8/13 car-car) and a constant 1 through
    // UserTagB — tags, not semantics the list itself interprets.
    // (mu16NumResults was spelled `munNumResults` here before the DWARF confirmed the
    // canonical spelling; SetNumResults/GetResult updated with it.)
    // -------------------------------------------------------------------------
    struct PrimitiveTestResult;

    struct CollisionResultList
    {
        void*            mpResults;         // +0x00  results-buffer base (DWARF CgsCollisionResultList.h:163 `void * mpaResults`)
        u32              mu32UserTagA;       // +0x04  caller tag A (custom-queue index on the vehicle paths)
        u16              mu16UserTagB;       // +0x08  caller tag B (the drivers pass 1)
        u16              mu16MaxNumResults;  // +0x0A  capacity the results buffer was sized for
        u16              mu16NumResults;     // +0x0C  live result count (sth target)
        u8               meResultType;       // +0x0E  result-record type id (0 == primitive-test, 80-byte stride)

        // DWARF CgsCollisionResultList.h:103 / :107: the results-buffer base (the generators seed and fill it through the non-const form).
        const void* GetResultsMemory() const { return mpResults; }
        // DWARF CgsCollisionResultList.h lists GetNumResults, GetMaxNumResults and the two AddResult overloads. ARTIST has no copy
        // of them: the contact generator job expands each. A full list keeps its last slot open and overwrites it.
        u16 GetNumResults() const { return mu16NumResults; }
        u16 GetMaxNumResults() const { return mu16MaxNumResults; }
        inline void AddResult(const PrimitiveTestResult* lpResult);
        void* GetResultsMemory() { return mpResults; }

        // DWARF CgsCollisionResultList.h. Declared only: no build holds a compiled copy or a caller, so the body is not known.
        s32 GetMaxResultsDataSize() const;
        s32 GetUsedResultsDataSize() const;

        // SetNumResults, DWARF CgsCollisionResultList.h:159, header-inline: the line generators expand it (0x8281319C, 0x82813BAC); the
        // triangle cache job, built without inlining, calls the copy 0x8280FFE8.
        void SetNumResults(u16 lu16NumResults) { mu16NumResults = lu16NumResults; }

        // GetLineTestResult @ 0x828A9EF8 (DWARF CgsCollisionResultList.h:142; the export is cut at `CollisionResu`) — the lu16Index'th
        // 112-byte line-test result record (asserts in range, :143). Header-inline: the assert names the header and its line 143, ARTIST
        // expands the body in ProcessTriangleCollisionLineTests (0x828C7194..0x828C71B4) and keeps one out-of-line copy for its other callers.
        const LineTestResult& GetLineTestResult(u16 lu16Index) const
        {
            CGS_ASSERT_AT(lu16Index < mu16NumResults, "lu16Index < mu16NumResults", CGS_ARTIST_CGSCOLLISIONRESULTLIST_HEADER, 143);
            return static_cast<const LineTestResult*>(mpResults)[lu16Index];
        }

        // The primitive-test view of the results; its assert is CgsCollisionResultList.h:148 (0x825EB4C0..0x825EB4DC).
        const PrimitiveTestResult& GetPrimitiveTestResult(u16 lu16Index) const;
    };

    // -------------------------------------------------------------------------
    // PrimitiveTestResult
    //
    // One narrow-phase primitive-vs-primitive test outcome -- the 80-byte record
    // the sphere-vs-triangle contact worker queues per hit, and the record type
    // meResultType == 0 lists carry (PrepareNewPrimitiveTestResultsList Mallocs
    // 80 * max; the worker copies 10 dwords at `80 * index + base`).
    //
    // ⭐ 2026-08-14 (walls leg 2): every field is now DWARF-NAMED verbatim
    // (DecFIGS dwarfdump CgsCollisionResult.h:60-70), retiring the "four
    // anonymous lanes" model. On the sphere-vs-triangle path Primitive0 is the
    // TRIANGLE and Primitive1 is the SPHERE -- proven by the kernel call-site's
    // record offsets (lTriangleNormal -> +0x00, lContactNormal -> +0x10,
    // lTriangleContactPoint -> +0x20, lSphereContactPoint -> +0x30) and the
    // worker's tail stores (surface tag -> +0x40, 0 -> +0x44, triangle index ->
    // +0x48 sth, sphere index -> +0x4A sth).
    // ⚠️ mu16TestIndex/muPad (+0x4C/+0x4E) are NOT written by the sphere worker
    // -- on the console they carry stack garbage into the queued copy. The
    // reconstruction zero-initialises them at the one build site instead
    // (deterministic; garbage is not reproducible), flagged there.
    // -------------------------------------------------------------------------
    struct CGS_ALIGN(16) PrimitiveTestResult
    {
        Vector3     mPrimitive0Normal;    // +0x00  DWARF :60 (triangle side's normal)
        Vector3     mPrimitive1Normal;    // +0x10  DWARF :61 (sphere side's normal; the kernel
                                          //         writes the SAME contact direction to both)
        Vector3Plus mPrimitive0Contact;   // +0x20  DWARF :62 (triangle contact point)
        Vector3Plus mPrimitive1Contact;   // +0x30  DWARF :63 (sphere contact point)
        u32     muPrimitive0Tag;      // +0x40  DWARF :64 (triangle surface tag)
        u32     muPrimitive1Tag;      // +0x44  DWARF :65 (sphere side: the worker stores 0)
        u16     muPrimitive0Index;    // +0x48  DWARF :66 (triangle index: 4*batch + lane)
        u16     muPrimitive1Index;    // +0x4A  DWARF :67 (sphere index)
        u16     mu16TestIndex;        // +0x4C  DWARF :68 (unwritten by the sphere worker)
        u16     muPad;                // +0x4E  DWARF :70

        // IsValid @ 0x82921378 — all four vectors finite in xyz, and both normal
        // vectors non-degenerate (some |component| > 2^-23). See the .cpp.
        bool IsValid() const;
    };

    CGS_STATIC_ASSERT((sizeof(PrimitiveTestResult) == 80),
                  "PrimitiveTestResult is the 80-byte result-list record "
                  "(pointer-free; the list stride is a contract)");

    // PrimitiveTestResult::IsValid @ 0x82921378: the four vectors hold no NaN, and neither normal is zero within rwmath's
    // EPSILON (0x821016C0, 2^-23). A header inline: ARTIST emits it among the contact job's functions, its only user.
    inline bool PrimitiveTestResult::IsValid() const
    {
        return rw::math::vpu::IsValid(mPrimitive0Normal)
            && rw::math::vpu::IsValid(mPrimitive1Normal)
            && rw::math::vpu::IsValid(mPrimitive0Contact.GetVector3())
            && rw::math::vpu::IsValid(mPrimitive1Contact.GetVector3())
            && !rw::math::vpu::IsZero(mPrimitive0Normal)
            && !rw::math::vpu::IsZero(mPrimitive1Normal);
    }

    inline void CollisionResultList::AddResult(const PrimitiveTestResult* lpResult)
    {
        static_cast<PrimitiveTestResult*>(mpResults)[mu16NumResults] = *lpResult;
        ++mu16NumResults;
        mu16NumResults = mu16NumResults < mu16MaxNumResults ? mu16NumResults : mu16MaxNumResults - 1;
    }

    inline const PrimitiveTestResult& CollisionResultList::GetPrimitiveTestResult(u16 lu16Index) const
    {
        CGS_ASSERT_AT(lu16Index < mu16NumResults, "lu16Index < mu16NumResults", CGS_ARTIST_CGSCOLLISIONRESULTLIST_HEADER, 148);
        return static_cast<const PrimitiveTestResult*>(mpResults)[lu16Index];
    }
}
}
