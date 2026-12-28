#pragma once

// ============================================================================
// GameShared/Jobs/PolygonSoupTester/PolygonSoupTesterJob.h
//
// PolygonSoupTesterJob -- the collision job context that runs polygon-soup tests
// off a job thread. Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// The console's own file path is baked into every assert in the family:
//   D:\P4\B5_MAIN\Burnout\MAIN\Code\GameShared\Jobs\PolygonSoupTester\PolygonSoupTesterJob.cpp
// (and PolygonSoupTester.cpp for the entry point), which is why this home sits under
// GameShared/Jobs/PolygonSoupTester/ rather than with the collision generator.
//
// X360 homes reconstructed in this pass (fill-worker wave 2, 2026-08-10):
//   PolygonSoupTesterJob::Execute                        @0x82915930  (107)
//   PolygonSoupTesterJob::ExecuteFillTriangleCacheStream  @0x82915D88 (145)
//   PolygonSoupTesterJob::FillTriangleCache               @0x82915FD0 (219)
//   PolygonSoupTesterJob::AllocateMemory                  @0x82916B98  (99)
//   PolygonSoupTesterJob::RunBoxQuery                     @0x82916D28  (46)
//   PolygonSoupTesterJob::LoadPrimitive                   @0x82916AB8   (8)
// The streamed line arm (descriptor type 4): ExecuteLineTest, the four LineTest* workers
// (only the nearest single-sided one has a body on the console) and RunLineQuery.
//   PolygonSoupTesterJob::ExecuteFillTriangleCache        @0x82915AE0 (170)
//
// ─── LAYOUT ──────────────────────────────────────────────────────────────────
// Every offset below is read out of the bodies, never guessed:
//   +0x00      (16 bytes)  never touched by any body in this family     [UNATTESTED]
//   +0x10      mpJobDescription        `a1[4] = a2` in Execute; `*(a1+16)` in the
//                                      stream arm
//   +0x14      (12 bytes)  never touched                                [UNATTESTED]
//   +0x20      maArena[102400]         the job's scratch arena; AllocateMemory
//                                      returns `a1 + 32 + cursor`
//   +0x19020   miAllocCursor           `*(a1 + 102432)`; the bump cursor, and the
//                                      value FillTriangleCache/RunBoxQuery save and
//                                      restore around their scoped allocations
//   +0x19024   maiFetchTags[7]         `a1[25609..25615] = -1` in Execute
//   sizeof     0x19040 == 102464       == PolygonSoupTesterEntry's `spuId * 0x19040`
//
// ============================================================================

#include "types.hpp"

#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"      // Sphere (by value, the query)
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"   // Triangle4 (the fill destination)
#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h" // AxisAlignedBox (the derived query box)
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsLineWithPolySoupListJobDesc.h" // the line arm's StreamCommand
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsTriangleList.h" // TriangleList (LoadPrimitives)

namespace CgsGeometric { struct PolygonSoupListSpatialMap; struct Line; }
namespace CgsMemory { struct SimpleDataStreamConsumer; }
namespace CgsSceneManager { namespace CgsCollision { struct CollisionJobDescription; struct CollisionResultList; } }

struct PolygonSoupTesterJob
{
    // The scratch arena AllocateMemory bump-allocates out of. The console's overflow
    // tripwire compares against this exact number (`>= 102400`), so it is the arena's
    // SIZE, not a count.
    static const s32 KI_ARENA_BYTES = 102400;

    // ------------------------------------------------------------------------
    // Execute @0x82915930 -- the job body. Resets the fetch tags and the bump
    // cursor, latches the descriptor, then switches on the descriptor's type byte.
    // lpvJobData is EA::Jobs::Job::SetData's payload, i.e. the CollisionBatch's
    // 256-byte descriptor slot.
    // ------------------------------------------------------------------------
    void Execute(void* lpvJobData);

    // ------------------------------------------------------------------------
    // ExecuteFillTriangleCacheStream @0x82915D88 -- drain the command stream: one
    // FillTriangleCache per posted command, one result posted back per command.
    // ------------------------------------------------------------------------
    void ExecuteFillTriangleCacheStream();

    // ------------------------------------------------------------------------
    // FillTriangleCache @0x82915FD0 -- sphere -> AABB -> level sweep -> per-leaf
    // extract. Returns the number of Triangle4 BATCHES written; the total triangle
    // overflow count is reported through lpiOutOverflow when non-NULL.
    // ------------------------------------------------------------------------
    u16 FillTriangleCache(const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap,
                          const CgsGeometric::Sphere*                    lpCacheSphere,
                          CgsGeometric::Triangle4*                       lpaDestinationTriangles,
                          u16                                            lu16MaxNumTriangleBatches,
                          s32*                                           lpiOutOverflow);

    // AllocateMemory @0x82916B98 -- align the cursor, hand back the arena slice,
    // advance the cursor by the aligned size.
    void* AllocateMemory(s32 liNumBytes, s32 liAlignment);

    // RunBoxQuery @0x82916D28 -- carve the two 2048-entry ping/pong buffers and the
    // node cache out of the arena and run the map's job-side box query. The cursor is
    // restored on the way out, so the buffers are scoped to the call.
    void RunBoxQuery(const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap,
                    const CgsGeometric::AxisAlignedBox*            lpQueryBox,
                    u16**                                          lppaOutResults,
                    s32*                                           lpiOutNumResults);

    // LoadPrimitive @0x82916AB8 -- `*a3 = a2`, eight instructions. On SPU this is the
    // DMA fetch of the primitive; on a shared-memory host it is the pointer itself.
    // The callers pass the address of their map local itself (`addi r31,r1,0x54` 0x82915CC0 / 0x82915EF4 / 0x8291643C).
    void LoadPrimitive(const CgsGeometric::PolygonSoupListSpatialMap*  lpSourceSpatialMap,
                       const CgsGeometric::PolygonSoupListSpatialMap** lppDestinationSpatialMap);

    // The fill arm's other loaders, the same on X360 (the SPU's DMA is a plain copy here;
    // ExecuteFillTriangleCache 0x82915D10 / 0x82915CF4 / 0x82915D6C call them):
    // LoadTriangleListDestination @0x82916928 -- `*a3 = a2`, the destination pointer;
    // LoadResultList @0x82916AD8 / SaveResults @0x82916B38 -- the 16-byte
    // CollisionResultList header copied word by word (source r4, destination r5).
    void LoadTriangleListDestination(CgsGeometric::Triangle4* lpSourceTriangleList,
                                     CgsGeometric::Triangle4** lppDestinationTriangleList);
    void LoadPrimitives(const CgsSceneManager::CgsCollision::TriangleList* lpSourceTriangleList,
                        CgsSceneManager::CgsCollision::TriangleList*       lpDestinationTriangleList);
    void LoadResultList(const CgsSceneManager::CgsCollision::CollisionResultList* lpSourceResultList,
                        CgsSceneManager::CgsCollision::CollisionResultList*       lpDestinationResultList);
    void SaveResults(const CgsSceneManager::CgsCollision::CollisionResultList* lpSourceResultList,
                     CgsSceneManager::CgsCollision::CollisionResultList*       lpDestinationResultList);

    // ExecuteFillTriangleCache @0x82915AE0 -- the synchronous fill arm (descriptor type 2): one FillTriangleCache into
    // the descriptor's own destination, the batch count written back into its results list.
    void ExecuteFillTriangleCache();

    // ExecuteLineTest -- the streamed line arm (descriptor type 4). Latch the map, bind a
    // consumer to the descriptor's stream, carve one 128-byte command slot, then drain the
    // stream through the LineTest* worker the descriptor's two flags pick.
    void ExecuteLineTest();

    // The four per-command workers: (consumer, result index, map, command). Only the
    // nearest single-sided one does anything on the console; the other three are empty.
    typedef CgsSceneManager::CgsCollision::LineWithPolySoupStreamJobDesc::StreamCommand LineStreamCommand;
    void LineTestSS(CgsMemory::SimpleDataStreamConsumer* lpConsumer, u32 luResultIndex,
                    const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap,
                    const LineStreamCommand* lpCommand);
    void LineTestDS(CgsMemory::SimpleDataStreamConsumer* lpConsumer, u32 luResultIndex,
                    const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap,
                    const LineStreamCommand* lpCommand);
    void LineTestNearestSS(CgsMemory::SimpleDataStreamConsumer* lpConsumer, u32 luResultIndex,
                           const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap,
                           const LineStreamCommand* lpCommand);
    void LineTestNearestDS(CgsMemory::SimpleDataStreamConsumer* lpConsumer, u32 luResultIndex,
                           const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap,
                           const LineStreamCommand* lpCommand);

    // RunLineQuery -- RunBoxQuery's segment twin: the same two scoped-by-the-caller 4 KB
    // ping/pong buffers and the call-scoped node cache, over the map's job-side segment query.
    void RunLineQuery(const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap,
                      const CgsGeometric::Line&                      lrLine,
                      u16**                                          lppaOutResults,
                      s32*                                           lpiOutNumResults);

    // --- members ------------------------------------------------------------
    u8   mauUnattested00[0x10];                       // X360 +0x00      [UNATTESTED]
    CgsSceneManager::CgsCollision::CollisionJobDescription* mpJobDescription; // X360 +0x10
    u8   mauUnattested14[0x0C];                       // X360 +0x14      [UNATTESTED]

    // The native arena begins at +0x20. The former PC-only 128-byte member
    // alignment moved it to +0x80 and changed every context stride. Keep the
    // byte arena's natural field placement; the sole global array supplies
    // its independently observed storage alignment. Original declarations
    // of worker/member alignment remain unrecovered.
    u8 maArena[KI_ARENA_BYTES];                       // X360 +0x20
    s32  miAllocCursor;                               // X360 +0x19020
    s32  maiFetchTags[7];                             // X360 +0x19024
};

// The six per-job-thread contexts the console's entry point indexes
// (`unk_83123940 + spuId * 0x19040`, spuId asserted < 6).
const s32 KI_NUM_POLYGON_SOUP_TESTER_JOBS = 6;
extern PolygonSoupTesterJob gaPolygonSoupTesterJobs[KI_NUM_POLYGON_SOUP_TESTER_JOBS];

CGS_STATIC_ASSERT(offsetof(PolygonSoupTesterJob, mpJobDescription) == 0x10, "ARTIST soup job descriptor");
CGS_STATIC_ASSERT(offsetof(PolygonSoupTesterJob, maArena) == 0x20, "ARTIST soup arena");
CGS_STATIC_ASSERT(offsetof(PolygonSoupTesterJob, miAllocCursor) == 0x19020, "ARTIST soup arena cursor");
CGS_STATIC_ASSERT(offsetof(PolygonSoupTesterJob, maiFetchTags) == 0x19024, "ARTIST soup fetch tags");
CGS_STATIC_ASSERT(sizeof(PolygonSoupTesterJob) == 0x19040, "ARTIST soup worker stride");
