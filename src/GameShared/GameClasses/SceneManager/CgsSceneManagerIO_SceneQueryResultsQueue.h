#pragma once

#include "types.hpp"
#include "BrnCommonTypes.h"                                                     // Vector3
#include "GameShared/GameClasses/Core/CgsAssert.h"                              // CGS_ASSERT
#ifndef CGS_ARTIST_CGSSCENEMANAGERMODULEIO_H_FILE   // ARTIST's spelling of the header the results queue lives in (string 0x820F2878)
#define CGS_ARTIST_CGSSCENEMANAGERMODULEIO_H_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsSceneManagerModuleIO.h"
#endif
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"                // CgsModule::VariableEventQueue<BUFSIZE,ALIGN> + AddEvent<EventT>
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerModuleIO.h"        // OutEventLineTestNearestResult (layout-pinned)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_LineTestFineResult.hpp" // OutEventLineTestFineResult + LineTestIntersection (type-1 records)
#include "GameShared/GameClasses/Geometric/Intersection/CgsPolygonSoupTests.h"   // CgsGeometric::IntersectLinePolygonSoupResult (DWARF LineTestResult, read by name)
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h"   // CgsCollision::LineTestResult

// -------- CgsSceneManager::SceneManagerIO::OutSceneQueryResultsQueue<SizeBytes> --------
//
// OutSceneQueryResultsQueue<N> is VariableEventQueue<N,16> + typed enqueue helpers. The
// AddTriangleCollisionLineTestNearestResult helper @ X360 0x828D1E90 (SizeBytes == 32768)
// builds an OutEventLineTestNearestResult record from a triangle-collision intersection and
// pushes it with event-type id 2.
//
//   a1 = this (queue)                                  (r3 -> r27)
//   a2 = lQueryId          (r4)  -> STORED at rec+0x28 (`stw r4, var_48`)  == mQueryId
//   a3 = lVolumeInstanceId (r6, 64-bit) -> STORED at rec+0x20 (`std r6, var_50`) == mVolumeInstanceId
//   a2b= lEntityId         (r5)  -> STORED at rec+0x2C (`stw r5, var_44`)  == mEntityId
//   a4 = lpIntersection (r7): pointer to a CgsCollision::CollisionResult -- the 112-byte record a
//        poly-soup line test writes (CollisionResultList::GetResult stride 0x70). This asm reads it
//        at +0x30 / +0x40 / +0x50 / +0x60; the record's field-level DWARF is not in the corpus, so
//        those reads stay documented raw offsets (the standing rule for job-output blobs).
//   a5 = lbHasIntersection (r8, clrlwi 24 -> bool). Stored UNCONDITIONALLY into rec+0x38
//        (mbIntersection) before the branch (stb r8, var_38(r1) @ 0x828D1EB4). When true, ALSO
//        copy fields from a4 (after asserting a4 != 0); when false, skip the copy and push the
//        rest of the record with only the three ids + mbIntersection written (the asm does NOT
//        memset/zero the stack image -- mPosition/mNormal/mfLineParam/tags are stack garbage on
//        the miss path).
//
// ⛔ CORRECTED 2026-09-02 (scene-query wave 1). The previous reading of this body said a2 and a3
//    were "spilled and never read back -> no observable effect" and typed them (s32, s64). The
//    three spills at 0x828D1EA0 / 0x828D1EA8 / 0x828D1EB0 land INSIDE the record being built
//    (the record is the sp+0x60 image `addi r4, r1, 0xD0+var_70` that AddEvent copies): var_48
//    == rec+0x28 == mQueryId, var_50 == rec+0x20 == mVolumeInstanceId, var_44 == rec+0x2C ==
//    mEntityId. Dropping them shipped every triangle-collision nearest result with a GARBAGE
//    query id -- the consumer (VehicleManager::ProcessAboveGroundLineTestsResults) decodes the
//    request type and car index out of exactly that word. Four callers pass the ids:
//    ProcessLineTestNearest @0x828D3C90 (queryId, INVALID entity, INVALID volume instance) and
//    ProcessTriangleCollisionLineTestNearests @0x828D4A48 / @0x828D4B20 (queryId, 0, 0).
//
// SOURCE reads (relative to a4):  +0x40 -> mPosition (rec+0x00), +0x30 -> mNormal (rec+0x10),
//   +0x50 -> mfLineParam (rec+0x30), +0x60 (packed u32): high16 -> mu16MaterialTag (rec+0x34),
//   low16 -> mu16GroupTag (rec+0x36). The dest field offsets match the producer-pinned
//   OutEventLineTestNearestResult layout (mbIntersection@+0x38, mfLineParam@+0x30,
//   mu16MaterialTag@+0x34, mu16GroupTag@+0x36; see CgsSceneManagerModuleIO.h).

namespace CgsSceneManager
{
namespace SceneManagerIO
{
    // ARTIST result payload header. The stored EntityIds follow its three words.
    struct OutCoarseQueryResult : public CgsModule::Event
    {
        static const s32 KI_EVENT_TYPE = 0;

        SceneQueryId mQueryId;              // +0x00
        s32          miNumResults;          // +0x04
        s32          miNumResultsAttempted; // +0x08
        // EntityId maEntityIds[miNumResults] follows at +0x0C.

        CgsSceneManager::EntityId*       GetEntityIds()
        { return reinterpret_cast<CgsSceneManager::EntityId*>(this + 1); }
        const CgsSceneManager::EntityId* GetEntityIds() const
        { return reinterpret_cast<const CgsSceneManager::EntityId*>(this + 1); }
    };

    template <s32 SizeBytes>
    class OutSceneQueryResultsQueue : public CgsModule::VariableEventQueue<SizeBytes, 16>
    {
    public:
        // DecFIGS CgsSceneManagerModuleIO.h:431. Reserve the typed result header and
        // space for the stored IDs the caller fills.
        EntityId* AllocateCoarseResult(SceneQueryId lQueryId, s32 liNumResults, s32 liNumResultsAttempted);

        // @ X360 0x828D1E90 (SizeBytes == 32768). a2/a3 are accepted (the X360 signature
        // spills them) but have no observable effect in this function body.
        bool AddTriangleCollisionLineTestNearestResult(SceneQueryId                         lQueryId,
                                                       EntityId                             lEntityId,
                                                       VolumeInstanceId                     lVolumeInstanceId,
                                                       const CgsCollision::LineTestResult*  lpIntersection,
                                                       bool                                 lbHasIntersection);

        // @ X360 0x828C4A08 (SizeBytes == 32768). DWARF CgsSceneManagerModuleIO.h:434
        //     LineTestIntersection * AddLineTestFineResult(SceneQueryId, int);
        // (RENAMED 2026-09-24, FX-SCENEMGR: this was spelled AllocateLineTestFineResult(s32, s32)
        // returning void*, a name inferred from the caller while the IDA symbol was truncated.)
        // Reserve a type-1 event of 16 + n * 64 bytes, write the header (query id, count) and
        // return the record area for the caller to fill in place.
        LineTestIntersection* AddLineTestFineResult(SceneQueryId lQueryId, s32 liNumIntersections);

        // @ X360 0x828C4A60 (SizeBytes == 32768). DWARF CgsSceneManagerModuleIO.h:446
        //     LineTestIntersection * AddTriangleCollisionLineTestResult(SceneQueryId, EntityId,
        //                             VolumeInstanceId, const LineTestResult *, int);
        // LineTestResult is `typedef IntersectLinePolygonSoupResult` (CgsCollisionResult.h:35) --
        // the 112-byte record CgsGeometric::IntersectLinePolygonSoupResult. One type-1
        // event, one 64-byte record per line-test result, every record stamped with the SAME two
        // caller ids. Its one caller is ProcessTriangleCollisionLineTests @0x828C6FB0 (ids 0, 0).
        LineTestIntersection* AddTriangleCollisionLineTestResult(SceneQueryId                         lQueryId,
                                                                 EntityId                             lEntityId,
                                                                 VolumeInstanceId                     lVolumeInstanceId,
                                                                 const CgsCollision::LineTestResult*  lpaResults,
                                                                 s32                                  liNumResults);

        // DWARF CgsSceneManagerModuleIO.h:90, header-inline: ARTIST has no function of this name and
        // ProcessLineTestFastDoubleSided 0x828D3DB0 inlines the body (the event on the stack, query id then flag,
        // `li r5,3` and the out-of-line typed AddEvent, its four call sites sharing one tail).
        void AddLineTestFastDoubleSidedResult(SceneQueryId lQueryId, bool lbIntersection)
        {
            OutEventLineTestFastDoubleSidedResult lEvent;
            lEvent.mQueryId       = lQueryId;
            lEvent.mbIntersection = lbIntersection;
            this->template AddEvent<OutEventLineTestFastDoubleSidedResult>(lEvent, 3);
        }

        // DWARF CgsSceneManagerModuleIO.h:84, header-inline: ARTIST has no function of this name; ProcessLineTestNearest 0x828D38C0
        // expands it at its two sites (the empty answer 0x828D3CA8.. and the fine hit 0x828D3D14..: the event on the stack, `li r5,2`
        // and the out-of-line typed AddEvent 0x828D06C8). The PS3 line table (CgsSceneManagerModuleIO.h:798..:806) stores the
        // query id, entity id, volume instance id, position, normal, line parameter, the two tags, then the flag.
        void AddLineTestNearestResult(SceneQueryId lQueryId, EntityId lEntityId, VolumeInstanceId lVolumeInstanceId,
                                      Vector3 lPosition, Vector3 lNormal, f32 lfLineParam,
                                      u16 lu16MaterialTag, u16 lu16GroupTag, bool lbIntersection);

        // DWARF CgsSceneManagerModuleIO.h:831..:833 (PS3 line table), header-inline: ARTIST has no function of this name;
        // ProcessSphereTestFast 0x828D4090 expands it at its four sites (the event on the stack, query id then flag,
        // `li r5,4` and the out-of-line typed AddEvent).
        void AddSphereTestFastResult(SceneQueryId lQueryId, bool lbIntersection)
        {
            OutEventSphereTestFastResult lEvent;
            lEvent.mQueryId       = lQueryId;
            lEvent.mbIntersection = lbIntersection;
            this->template AddEvent<OutEventSphereTestFastResult>(lEvent, 4);
        }

        // DWARF CgsSceneManagerModuleIO.h:118, header-inline: ARTIST has no function of this name; ProcessVolumeTestDeepest
        // 0x828D4460 inlines it at its three sites (the event on the stack, `li r5,5` and the out-of-line typed AddEvent
        // 0x828D0838, one shared tail). The PS3 line table (CgsSceneManagerModuleIO.h:906 / :907 / :908) stores the depth,
        // the query id, then the flag.
        void AddVolumeTestDeepestResult(SceneQueryId lQueryId, f32 lfDepth, bool lbIntersection)
        {
            OutEventVolumeTestDeepestResult lEvent;
            lEvent.mfDepth        = lfDepth;
            lEvent.mQueryId       = lQueryId;
            lEvent.mbIntersection = lbIntersection;
            this->template AddEvent<OutEventVolumeTestDeepestResult>(lEvent, 5);
        }

        // DWARF CgsSceneManagerModuleIO.h:124, header-inline (no ARTIST function of the name): ProcessFineVolumeTest
        // 0x828CE328 expands it at both sites. A type-6 record of the 8-byte header and one EntityId per hit (the PS3
        // line table: :922 the allocation, :924 the query id, :925 the count); the caller fills the returned id array.
        // The third parameter, DWARF's `const uint16_t *`, is not read by the body.
        EntityId* AddVolumeTestFineResult(SceneQueryId lQueryId, s32 liNumEntities, const u16* /*lpau16Results*/)
        {
            OutEventVolumeTestFineResult* lpEvent = static_cast<OutEventVolumeTestFineResult*>(
                this->AllocateEvent(6, static_cast<s32>(sizeof(OutEventVolumeTestFineResult) + liNumEntities * sizeof(EntityId))));
            lpEvent->mQueryId      = lQueryId;
            lpEvent->miNumEntities = liNumEntities;
            return lpEvent->GetEntityIds();
        }
    };

    template <s32 SizeBytes>
    EntityId* OutSceneQueryResultsQueue<SizeBytes>::AllocateCoarseResult(
        SceneQueryId lQueryId, s32 liNumResults, s32 liNumResultsAttempted)
    {
        OutCoarseQueryResult* lpResult = static_cast<OutCoarseQueryResult*>(this->AllocateEvent(
            OutCoarseQueryResult::KI_EVENT_TYPE,
            sizeof(OutCoarseQueryResult) + liNumResults * sizeof(EntityId)));
        lpResult->mQueryId = lQueryId;
        lpResult->miNumResults = liNumResults;
        lpResult->miNumResultsAttempted = liNumResultsAttempted;
        return lpResult->GetEntityIds();
    }

    template <s32 SizeBytes>
    void OutSceneQueryResultsQueue<SizeBytes>::AddLineTestNearestResult(
        SceneQueryId lQueryId, EntityId lEntityId, VolumeInstanceId lVolumeInstanceId,
        Vector3 lPosition, Vector3 lNormal, f32 lfLineParam,
        u16 lu16MaterialTag, u16 lu16GroupTag, bool lbIntersection)
    {
        OutEventLineTestNearestResult lEvent;
        lEvent.mQueryId          = lQueryId;            // :798
        lEvent.mEntityId         = lEntityId;           // :799
        lEvent.mVolumeInstanceId = lVolumeInstanceId;   // :800
        lEvent.mPosition         = lPosition;           // :801
        lEvent.mNormal           = lNormal;             // :802
        lEvent.mfLineParam       = lfLineParam;         // :803
        lEvent.mu16MaterialTag   = lu16MaterialTag;     // :804
        lEvent.mu16GroupTag      = lu16GroupTag;        // :805
        lEvent.mbIntersection    = lbIntersection;      // :806
        this->template AddEvent<OutEventLineTestNearestResult>(lEvent, 2);
    }

    template <s32 SizeBytes>
    bool OutSceneQueryResultsQueue<SizeBytes>::AddTriangleCollisionLineTestNearestResult(
        SceneQueryId                         lQueryId,
        EntityId                             lEntityId,
        VolumeInstanceId                     lVolumeInstanceId,
        const CgsCollision::LineTestResult*  lpIntersection,
        bool                                 lbHasIntersection)
    {
        // The asm builds the record on an UNINITIALISED stack image -- no memset.
        OutEventLineTestNearestResult lEvent;

        // The three argument spills ARE the record's id fields (0x828D1EA0 / 0x828D1EA8 / 0x828D1EB0).
        lEvent.mQueryId          = lQueryId;           // rec+0x28 <- r4
        lEvent.mEntityId         = lEntityId;          // rec+0x2C <- r5
        lEvent.mVolumeInstanceId = lVolumeInstanceId;  // rec+0x20 <- r6 (std)

        // stb r8, var_38(r1) at 0x828D1EB4 writes lbHasIntersection into rec+0x38
        // (mbIntersection) UNCONDITIONALLY, before the branch on lbHasIntersection.
        lEvent.mbIntersection = lbHasIntersection;

        if (lbHasIntersection)
        {
            CGS_ASSERT_STREAM_AT(lpIntersection != 0, "Expected intersection result\n",
                                 CGS_ARTIST_CGSSCENEMANAGERMODULEIO_H_FILE, 887);

            // The PS3 line table (CgsSceneManagerModuleIO.h:888 / :889 / :890 / :891 / :892): position, normal, line parameter, tags.
            lEvent.mPosition       = lpIntersection->mPosition;                              // rec+0x00 <- src+0x40
            lEvent.mNormal         = lpIntersection->mTriangleNormal;                        // rec+0x10 <- src+0x30
            lEvent.mfLineParam     = lpIntersection->mParam.GetFloat();                                 // rec+0x30 <- src+0x50
            lEvent.mu16MaterialTag = static_cast<u16>(lpIntersection->muSurfaceTag >> 16);   // high 16 -> rec+0x34
            lEvent.mu16GroupTag    = static_cast<u16>(lpIntersection->muSurfaceTag);         // low 16  -> rec+0x36
        }

        // Typed convenience overload: liSize == sizeof(OutEventLineTestNearestResult),
        // event-type id == 2.
        return this->template AddEvent<OutEventLineTestNearestResult>(lEvent, 2);
    }

    // -------- AddLineTestFineResult  @ X360 0x828C4A08 --------
    //   0x828C4A24  slwi r11, n, 6 ; addi r5, r11, 0x10 ; li r4, 1
    //   0x828C4A30  bl VariableEventQueue<32768,16>::AllocateEvent(this, 1, n * 64 + 16)
    //   0x828C4A38  addi r3, ev, 0x10              -- the returned record area
    //   0x828C4A3C  stw id, 0(ev) ; stw n, 4(ev)   -- mQueryId / miNumIntersections
    // mafPad is not written. (ProcessLineTestFine @0x828CDCD0 calls it for its empty answer and
    // inlines the identical four instructions for its non-empty one.)
    template <s32 SizeBytes>
    LineTestIntersection* OutSceneQueryResultsQueue<SizeBytes>::AddLineTestFineResult(
        SceneQueryId lQueryId, s32 liNumIntersections)
    {
        OutEventLineTestFineResult* lpEvent = static_cast<OutEventLineTestFineResult*>(
            this->AllocateEvent(1, (liNumIntersections << 6) + static_cast<s32>(sizeof(OutEventLineTestFineResult))));
        lpEvent->mQueryId           = lQueryId;             // stw r30, 0(r11)
        lpEvent->miNumIntersections = liNumIntersections;   // stw r31, 4(r11)
        return lpEvent->GetIntersections();                 // addi r3, r11, 0x10
    }

    // -------- AddTriangleCollisionLineTestResult  @ X360 0x828C4A60 --------
    //   0x828C4A74..8C  AllocateEvent(this, 1, n * 64 + 16) ; stw id, 0(ev) ; stw n, 4(ev)
    //   0x828C4A98      r3 = ev + 0x10 (returned) ; nothing more when n <= 0 (`ble`)
    //   per record i (src r10 = results + 0x30 + 0x70*i, dst r11 = ev + 0x30 + 0x40*i):
    //     0x828C4AC0  stw lEntityId        -> dst.mEntityId         (+0x28)
    //     0x828C4AC8  std lVolumeInstanceId -> dst.mVolumeInstanceId (+0x20)
    //     0x828C4ACC  lvx src+0x40 -> stvx dst+0x00 : mPosition
    //     0x828C4AD8  lvx src+0x30 -> stvx dst+0x10 : mNormal (the triangle normal)
    //     0x828C4AE0  lfs src+0x50 -> stfs dst+0x2C : mfLineParam (lane 0 of the splatted t)
    //     0x828C4AE8  lhz src+0x60 -> sth dst+0x30  : mu16MaterialTag (the tag's HIGH half)
    //     0x828C4AF0  lwz src+0x60 -> sth dst+0x32  : mu16GroupTag    (the tag's LOW half)
    // The two halves are read as a big-endian halfword and the low half of the word; on this host
    // they are the tag's value bits [16..31] and [0..15].
    template <s32 SizeBytes>
    LineTestIntersection* OutSceneQueryResultsQueue<SizeBytes>::AddTriangleCollisionLineTestResult(
        SceneQueryId                         lQueryId,
        EntityId                             lEntityId,
        VolumeInstanceId                     lVolumeInstanceId,
        const CgsCollision::LineTestResult*  lpResults,
        s32                                  liNumResults)
    {
        OutEventLineTestFineResult* lpEventData = static_cast<OutEventLineTestFineResult*>(
            this->AllocateEvent(1, sizeof(OutEventLineTestFineResult) + liNumResults * sizeof(LineTestIntersection)));
        lpEventData->mQueryId = lQueryId;
        lpEventData->miNumIntersections = liNumResults;

        LineTestIntersection* lpIntersections = lpEventData->GetIntersections();
        for (s32 liIntersectionIndex = 0; liIntersectionIndex < liNumResults; ++liIntersectionIndex)
        {
            lpIntersections[liIntersectionIndex].mEntityId = lEntityId;
            lpIntersections[liIntersectionIndex].mVolumeInstanceId = lVolumeInstanceId;
            lpIntersections[liIntersectionIndex].mPosition = lpResults[liIntersectionIndex].mPosition;
            lpIntersections[liIntersectionIndex].mNormal = lpResults[liIntersectionIndex].mTriangleNormal;
            lpIntersections[liIntersectionIndex].mfLineParam = lpResults[liIntersectionIndex].mParam.GetFloat();
            lpIntersections[liIntersectionIndex].mu16MaterialTag = static_cast<u16>(lpResults[liIntersectionIndex].muSurfaceTag >> 16);
            lpIntersections[liIntersectionIndex].mu16GroupTag = static_cast<u16>(lpResults[liIntersectionIndex].muSurfaceTag);
        }
        return lpIntersections;
    }
}
}
