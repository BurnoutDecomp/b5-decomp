// ============================================================================
// GameShared/Jobs/PolygonSoupTester/PolygonSoupTesterJob.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. The console's own path for this TU is
// baked into every assert here:
//   D:\P4\B5_MAIN\Burnout\MAIN\Code\GameShared\Jobs\PolygonSoupTester\PolygonSoupTesterJob.cpp
//
//   Execute                        @0x82915930  (107)  :112
//   ExecuteFillTriangleCacheStream @0x82915D88  (145)  :185 :186 :187
//   FillTriangleCache              @0x82915FD0  (219)  :240 :241
//   AllocateMemory                 @0x82916B98   (99)  :987
//   RunBoxQuery                    @0x82916D28   (46)
//   LoadPrimitive                  @0x82916AB8    (8)
//   ExecuteLineTest
//   LineTestNearestSS
//   LineTestSS / LineTestDS / LineTestNearestDS / RunLineQuery
// ============================================================================

#include "SDKs/EATech/rwcollision/volume_debug_access.h"                               // rw::collision::VEC_EPSILON: ARTIST runs it first (0x82CD31F8)
#include "GameShared/Jobs/PolygonSoupTester/PolygonSoupTesterJob.h"

#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"        // the default values (0x82CD3200 .. 0x82CD3240)
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"                     // NULLResourcePtr (0x82CD3248)
#include "GameShared/GameClasses/Core/CgsAssert.h"                                    // CGS_ASSERT
#define CGS_ARTIST_FILE_CGSREADONLYOBJECTCACHE_H "..\\..\\GameClasses\\Containers/CgsReadOnlyObjectCache.h"   // ARTIST 0x821005FC
#include "GameShared/Jobs/CgsJobAssert.h"                                             // the job form of the shared inlines' assertions (0x8291712C, 0x82917260)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                            // gpDebugPrint (the two named gates)
#include "GameShared/GameClasses/Containers/CgsReadOnlyObjectCache.h"                 // ReadOnlyObjectCache<>
#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"               // TestAxisAlignedBoxAxisAlignedBox
#include "GameShared/GameClasses/Geometric/Intersection/CgsPolygonSoupTests.h"        // ExtractTriangle4ListIntersectingSphere
#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoup.h"   // PolygonSoup
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"                 // Triangle4
#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h"            // AxisAlignedBox
#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoupListSpatialMap.h"
#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoupSpacialNode.h"
#include "GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamConsumer.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsCollisionJobDescription.h"
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h"         // CollisionResultList (the fill arm's header copies)
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsFillTriangleCacheJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsFillTriangleCacheStreamJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsLineWithPolySoupListJobDesc.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsLine.h"                                    // Line (the line arm's command)

#include <xtl.h>

// The six per-job-thread contexts (X360 unk_83123940, stride 0x19040).
// All six original context addresses (83123940 + i*19040) are 64-byte aligned.
// This preserves observed ARRAY STORAGE alignment, not an original type/member declaration.
CGS_ALIGN(64) PolygonSoupTesterJob gaPolygonSoupTesterJobs[KI_NUM_POLYGON_SOUP_TESTER_JOBS];

using CgsSceneManager::CgsCollision::CollisionJobDescription;
using CgsSceneManager::CgsCollision::CollisionResultList;
using CgsSceneManager::CgsCollision::FillTriangleCacheJobDesc;
using CgsSceneManager::CgsCollision::FillTriangleCacheStreamJobDesc;
using CgsSceneManager::CgsCollision::LineWithPolySoupStreamJobDesc;

namespace
{
    // The two job-side query buffers RunBoxQuery and RunLineQuery carve: 2048 ENTRIES each,
    // so 4096 BYTES (the console passes both numbers; 4096 == 2048 * sizeof(u16)).
    const s32 KI_QUERY_BUFFER_ENTRIES = 2048;
    const s32 KI_QUERY_BUFFER_BYTES   = KI_QUERY_BUFFER_ENTRIES * static_cast<s32>(sizeof(u16));
}

// THE NAMES OF THE LOCALS ARE OURS: no DWARF or PS3 symbol of this job names them. At /Od the compiler gives a function's locals their
// stack slots in the order of a hash of the names (sixteen groups; inside one group the last declared comes first), so ARTIST's slots
// in Execute, FillTriangleCache and LineTestNearestSS limit which names are possible. The two functions that share locals agree on
// them. A for loop's index has its slot among the function's own locals there: it is declared before the loop.

// The job-side assertion as ARTIST expands it in this TU (AllocateMemory 0x82916C10..0x82916C6C):
// PrintStringed(file, 0, line, message) and the MSR[SE] trap, twice, each expansion with its own
// copies of the literals (this TU is compiled /Od, so nothing pools them: "Trying to use too much
// memory" sits at both 0x821004AC and 0x8210052C). The trap with its r12 save is the shared
// CGS_JOB_ASSERT_BREAK (CgsJobAssertBuffer.h), the same sequence as the job entry points
// (PolygonSoupTester.cpp, RadixSort.cpp).
#include "GameShared/Jobs/CgsJobAssertBuffer.h"
#define POLYGONSOUPTESTERJOB_CPP "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\PolygonSoupTester\\PolygonSoupTesterJob.cpp"
#define POLYGONSOUPTESTER_JOB_ASSERT(condition, line, message)              \
    if (!(condition))                                                      \
        POLYGONSOUPTESTER_JOB_FAIL(line, message)
#define POLYGONSOUPTESTER_JOB_FAIL(line, message)                          \
    {                                                                      \
        CGS_JOB_ASSERT_LOG(POLYGONSOUPTESTERJOB_CPP, line, message);       \
        CGS_JOB_ASSERT_BREAK();                                            \
        CGS_JOB_ASSERT_LOG(POLYGONSOUPTESTERJOB_CPP, line, message);       \
        CGS_JOB_ASSERT_BREAK();                                            \
    }

// The line arm carves its result as one 128-byte arena slot and the stream copies a whole
// aligned result per line, so the one-record block must be exactly that slot.
CGS_STATIC_ASSERT((sizeof(LineWithPolySoupStreamJobDesc::StreamResult) == 128),
              "StreamResult is the 16-byte header plus one 112-byte hit record");

// ----------------------------------------------------------------------------
// Execute @0x82915930 (107)
//
//   a1[25609..25615] = -1        -> maiFetchTags, all seven, in the console's own
//                                   scrambled store order (25613 before 25612 --
//                                   scheduling, not semantics)
//   a1[4]            = a2        -> mpJobDescription
//   a1[25608]        = 0         -> miAllocCursor
//   switch (CollisionJobDescription::GetType(a1[4])) { 2 / 3 / 4 }
//   default: assert "false" at :112
// ----------------------------------------------------------------------------
void PolygonSoupTesterJob::Execute(void* lpvJobData)
{
    // Four locals set to -1 and never read (0x82915944..0x82915960: 0x5C, 0x58, 0x50, 0x54(r1)), then the seven tags in
    // this order. PROVISIONAL NAMES: no DWARF/PS3 name for this job.
    s32 liResultTag = -1;
    s32 liDataTag = -1;
    s32 liMapTag = -1;
    s32 liJobTag = -1;

    maiFetchTags[0] = -1;
    maiFetchTags[1] = -1;
    maiFetchTags[2] = -1;
    maiFetchTags[4] = -1;
    maiFetchTags[3] = -1;
    maiFetchTags[5] = -1;
    maiFetchTags[6] = -1;

    mpJobDescription = static_cast<CollisionJobDescription*>(lpvJobData);
    miAllocCursor    = 0;

    switch (mpJobDescription->GetCollisionType())
    {
    case CgsSceneManager::CgsCollision::E_COLLISIONJOB_LINE_WITH_POLYSOUP_STREAM:
        ExecuteLineTest();
        break;

    case CgsSceneManager::CgsCollision::E_COLLISIONJOB_FILL_TRIANGLE_CACHE:
        ExecuteFillTriangleCache();
        break;

    case CgsSceneManager::CgsCollision::E_COLLISIONJOB_FILL_TRIANGLE_CACHE_STREAM:
        ExecuteFillTriangleCacheStream();
        break;

    default:
        POLYGONSOUPTESTER_JOB_FAIL(112, "false");
        break;
    }
}

// ----------------------------------------------------------------------------
// ExecuteFillTriangleCacheStream @0x82915D88 (145)
//
// Three entry tripwires (:185 "No job description\n", :186 "No spacial map\n",
// :187 "No stream producer\n" -- the misspelling is the console's), then:
//   LoadPrimitive(GetSpacialMap(), &lpMap)
//   SimpleDataStreamConsumer::Construct(&lConsumer, GetStreamProducer(), 0, 0)
//   lpCommand = AllocateMemory(128, 128)
//   lpResult  = AllocateMemory(128, 128)
//   while (!lConsumer.ReadCo(lpCommand, &luIndex)) {
//       lpResult->batches = FillTriangleCache(lpMap, lpCommand,
//                                             lpCommand->mpDestinationTriangles,
//                                             lpCommand->mu16MaxNumTriangleBatches,
//                                             &lpResult->overflow);
//       lConsumer.AddResult(lpResult, luIndex);
//   }
//   lConsumer.Destruct()
//
// ⭐ The result's overflow slot is `v14 + 2` in `_WORD*` units == +4 bytes, i.e.
// StreamResult::miOverflow -- and the batch count goes to +0, StreamResult::
// mu16NumCachedTriangleBatches. Both match the record the committed
// EndUpdateTriangleCaches already reads back.
// ----------------------------------------------------------------------------
void PolygonSoupTesterJob::ExecuteFillTriangleCacheStream()
{
    FillTriangleCacheStreamJobDesc* lpDescription = static_cast<FillTriangleCacheStreamJobDesc*>(mpJobDescription);

    POLYGONSOUPTESTER_JOB_ASSERT(lpDescription != NULL, 185, "No job description\n");
    POLYGONSOUPTESTER_JOB_ASSERT(lpDescription->GetSpatialMapPointer() != NULL, 186, "No spacial map\n");
    POLYGONSOUPTESTER_JOB_ASSERT(lpDescription->GetDataStreamProducer() != NULL, 187, "No stream producer\n");

    const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap;
    LoadPrimitive(lpDescription->GetSpatialMapPointer(), &lpSpatialMap);

    CgsMemory::SimpleDataStreamConsumer lConsumer;
    lConsumer.Construct(lpDescription->GetDataStreamProducer(), NULL, 0);

    // Both records are a whole 128-byte aligned arena slot, not sizeof(record).
    FillTriangleCacheStreamJobDesc::StreamCommand* lpCommand =
        static_cast<FillTriangleCacheStreamJobDesc::StreamCommand*>(AllocateMemory(128, 128));
    FillTriangleCacheStreamJobDesc::StreamResult* lpResult =
        static_cast<FillTriangleCacheStreamJobDesc::StreamResult*>(AllocateMemory(128, 128));

    u32 luCommandIndex;
    while (lConsumer.ReadCo(lpCommand, &luCommandIndex) == 0)
    {
        lpResult->mu16NumCachedTriangleBatches =
            FillTriangleCache(lpSpatialMap, &lpCommand->mCacheSphere, lpCommand->mpDestinationTriangles,
                              lpCommand->mu16MaxNumTriangleBatches, &lpResult->miOverflow);
        lConsumer.AddResult(lpResult, luCommandIndex);
    }

    lConsumer.Destruct();
}

// ----------------------------------------------------------------------------
// FillTriangleCache @0x82915FD0 (219)
//
//   :240 "No spacial map\n" / :241 "No triangle list destination\n"
//   save miAllocCursor
//   box = { sphere.pos - splat(sphere.radius), sphere.pos + splat(sphere.radius) }
//         (GetRadius/GetPosition then rw::math::vpu::operator+ and operator-, then
//          AxisAlignedBox::Set(v1 = min, v2 = max) -- the register order at
//          0x82915FD0's `lvx128 v2,[v50]` / `lvx128 v1,[v53]` pins which is which)
//   leafCacheStorage = AllocateMemory(8, 128)
//   RunBoxQuery(map, &box, &lpaLeafIndices, &liNumLeafIndices)
//   leafCache.Construct(map->GetPolygonSoup(0), map->GetNumLeafNodes(), 0, 1)
//   for each returned leaf index:
//       leaf = leafCache.Get(index)
//       if (TestAxisAlignedBoxAxisAlignedBox(leaf->mBox, box))
//           written += ExtractTriangle4ListIntersectingSphere(
//                          leaf->mpPolygonSoup, sphere,
//                          &dest[written], maxBatches - written, &overflow)
//       leafCache.Release(leaf)
//   restore miAllocCursor; *lpiOutOverflow = overflow; return written
// ----------------------------------------------------------------------------
u16 PolygonSoupTesterJob::FillTriangleCache(
    const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap,
    const CgsGeometric::Sphere*                    lpCacheSphere,
    CgsGeometric::Triangle4*                       lpaDestinationTriangles,
    u16                                            lu16MaxNumTriangleBatches,
    s32*                                           lpiOutOverflow)
{
    CgsGeometric::Sphere         lSphere;
    CgsGeometric::AxisAlignedBox lCacheSphereBox;

    POLYGONSOUPTESTER_JOB_ASSERT(lpSpatialMap != NULL, 240, "No spacial map\n");
    POLYGONSOUPTESTER_JOB_ASSERT(lpaDestinationTriangles != NULL, 241, "No triangle list destination\n");

    const s32 liMemoryCursor = miAllocCursor;

    lSphere = *lpCacheSphere;
    lCacheSphereBox.Set(lSphere.GetPosition() - lSphere.GetRadius(),
                  lSphere.GetPosition() + lSphere.GetRadius());

    // The leaf cache lives in the arena, scoped to this call by the cursor save and restore.
    CgsContainers::ReadOnlyObjectCache<CgsGeometric::PolygonSoupLeafNode>* lpLeafNodeCache =
        static_cast<CgsContainers::ReadOnlyObjectCache<CgsGeometric::PolygonSoupLeafNode>*>(
            AllocateMemory(sizeof(CgsContainers::ReadOnlyObjectCache<CgsGeometric::PolygonSoupLeafNode>), 128));

    s32  liNumOverflow = 0;
    u16* lpaLeafNodeIndices;
    s32  liNumResults;
    RunBoxQuery(lpSpatialMap, &lCacheSphereBox, &lpaLeafNodeIndices, &liNumResults);

    lpLeafNodeCache->Construct(lpSpatialMap->GetPolygonSoup(0), lpSpatialMap->GetNumLeafNodes(), 0, 1);

    s32       liTotalBatches    = 0;
    const s32 liMaxTriangleBatches = lu16MaxNumTriangleBatches;

    s32 liNodeIndex;
    for (liNodeIndex = 0; liNodeIndex < liNumResults; ++liNodeIndex)
    {
        const CgsGeometric::PolygonSoupLeafNode* lpLeafNode = lpLeafNodeCache->Get(lpaLeafNodeIndices[liNodeIndex]);

        if (CgsGeometric::TestAxisAlignedBoxAxisAlignedBox(lpLeafNode->mBox, lCacheSphereBox).GetBool())
        {
            const CgsGeometric::PolygonSoup* lpPolygonSoup = lpLeafNode->mpPolygonSoup;
            s32                              liOverflow;
            liTotalBatches += CgsGeometric::ExtractTriangle4ListIntersectingSphere(
                *lpPolygonSoup, lSphere, lpaDestinationTriangles + liTotalBatches, liMaxTriangleBatches - liTotalBatches,
                &liOverflow);
            liNumOverflow += liOverflow;
        }

        lpLeafNodeCache->Release(lpLeafNode);
    }

    miAllocCursor = liMemoryCursor;

    if (lpiOutOverflow)
    {
        *lpiOutOverflow = liNumOverflow;
    }

    return static_cast<u16>(liTotalBatches);
}

// ----------------------------------------------------------------------------
// AllocateMemory @0x82916B98 (99)
//
//   if (align(cursor,al) + align(size,al) >= 102400) assert :987
//   cursor  = align(cursor, al)
//   result  = this + 32 + cursor            <- the arena, reached BY NAME here
//   cursor += align(size, al)
//
// ⚠️ The console's overflow test uses the PRE-ADVANCE cursor and does NOT return null
// on failure -- it asserts and then allocates anyway. Reproduced as shipped.
// ----------------------------------------------------------------------------
void* PolygonSoupTesterJob::AllocateMemory(s32 liNumBytes, s32 liAlignment)
{
    // /Od: the aligned cursor and size are recomputed in each statement (ARTIST keeps one
    // local, the result at 0x50(r1)); `x + (alignment - 1)` evaluates the bias first.
    if (!((((miAllocCursor + (liAlignment - 1)) & ~(liAlignment - 1))
           + ((liNumBytes + (liAlignment - 1)) & ~(liAlignment - 1))) < KI_ARENA_BYTES))
    {
        POLYGONSOUPTESTER_JOB_FAIL(987, "Trying to use too much memory");
    }

    miAllocCursor = (miAllocCursor + (liAlignment - 1)) & ~(liAlignment - 1);

    void* lpvResult = maArena + miAllocCursor;

    miAllocCursor = miAllocCursor + ((liNumBytes + (liAlignment - 1)) & ~(liAlignment - 1));

    return lpvResult;
}

// ----------------------------------------------------------------------------
// RunBoxQuery @0x82916D28 (46)
//
//   params = { AllocateMemory(4096,128), AllocateMemory(4096,128), 2048 }
//   saved  = miAllocCursor
//   cache  = AllocateMemory(8,128)
//   result = map->RunJobQuery(box, &params, out, count, cache)
//   miAllocCursor = saved
//
// ⚠️ NOTE THE ASYMMETRY, IT IS THE CONSOLE'S: the cursor is captured AFTER the two
// 4 KB buffers are carved and restored at the end, so the NODE CACHE is scoped to the
// call but the two query buffers are NOT -- they stay live in the caller's arena
// window, which is exactly what lets RunJobQuery hand one of them back as the result
// array. Reproduced verbatim; getting this backwards would return a dangling buffer.
//
// ⚠️ 4096 is a byte size and 2048 is an ENTRY count -- 4096 == 2048 * sizeof(u16).
// The relationship is written out rather than reproduced as two magic numbers.
//
// void on the console: 0x82916DB8's RunJobQuery result is never kept (r3 is dead after the
// call). This TU is compiled /Od (build_x360.py PATH_FLAGS): statement order is the source
// order and every local lives in its own frame slot, which the compiler orders by its symbol
// table (a hash of the names), not by declaration. The node cache carries the name the PS3
// DWARF gives RunJobQuery's parameter (lpSpacialNodeCache, CgsPolygonSoupListSpatialMap.cpp:481),
// which puts it at ARTIST's 0x64(r1) with the saved cursor at 0x50(r1); the cursor's own name
// is not attested (no DWARF for this SPU job).
// ----------------------------------------------------------------------------
void PolygonSoupTesterJob::RunBoxQuery(
    const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap,
    const CgsGeometric::AxisAlignedBox*            lpQueryBox,
    u16**                                          lppaOutResults,
    s32*                                           lpiOutNumResults)
{
    CgsGeometric::PolygonSoupListSpatialMap::PolygonSoupJobQueryParams lParams;
    lParams.miQueryBufferSize = KI_QUERY_BUFFER_ENTRIES;
    lParams.mpaQueryBufferA   = static_cast<u16*>(AllocateMemory(KI_QUERY_BUFFER_BYTES, 128));
    lParams.mpaQueryBufferB   = static_cast<u16*>(AllocateMemory(KI_QUERY_BUFFER_BYTES, 128));

    const s32 liSavedAllocCursor = miAllocCursor;

    CgsContainers::ReadOnlyObjectCache<CgsGeometric::PolygonSoupSpacialNode>* lpSpacialNodeCache =
        static_cast<CgsContainers::ReadOnlyObjectCache<CgsGeometric::PolygonSoupSpacialNode>*>(
            AllocateMemory(static_cast<s32>(sizeof(CgsContainers::ReadOnlyObjectCache<
                                                       CgsGeometric::PolygonSoupSpacialNode>)),
                           128));

    lpSpatialMap->RunJobQuery(*lpQueryBox, &lParams, lppaOutResults, lpiOutNumResults, lpSpacialNodeCache);

    miAllocCursor = liSavedAllocCursor;
}

// LoadTriangleListDestination @0x82916928 (7): `*a3 = a2`, as LoadPrimitive.
void PolygonSoupTesterJob::LoadTriangleListDestination(CgsGeometric::Triangle4*  lpSourceTriangleList,
                                                       CgsGeometric::Triangle4** lppDestinationTriangleList)
{
    *lppDestinationTriangleList = lpSourceTriangleList;
}

// 0x82916988, without a caller. ARTIST leaves it unnamed; the name is that of the contact generator job's function with the same two
// parameters and the same asserts (0x829210F0), and the copy is the list's eight bytes.
void PolygonSoupTesterJob::LoadPrimitives(const CgsSceneManager::CgsCollision::TriangleList* lpSourceTriangleList,
                                          CgsSceneManager::CgsCollision::TriangleList*       lpDestinationTriangleList)
{
    POLYGONSOUPTESTER_JOB_ASSERT(lpSourceTriangleList != NULL, 766, "lpSourceTriangleList != NULL");
    POLYGONSOUPTESTER_JOB_ASSERT(lpDestinationTriangleList != NULL, 767, "lpDestinationTriangleList != NULL");
    *lpDestinationTriangleList = *lpSourceTriangleList;
}

// LoadPrimitive @0x82916AB8 (8): `*a3 = a2`.
void PolygonSoupTesterJob::LoadPrimitive(const CgsGeometric::PolygonSoupListSpatialMap*  lpSourceSpatialMap,
                                         const CgsGeometric::PolygonSoupListSpatialMap** lppDestinationSpatialMap)
{
    *lppDestinationSpatialMap = lpSourceSpatialMap;
}

// LoadResultList @0x82916AD8 (24) / SaveResults @0x82916B38 (24): the whole 16-byte header,
// four words through the /Od copy temporaries at -0x10/-0xC(r1).
void PolygonSoupTesterJob::LoadResultList(const CgsSceneManager::CgsCollision::CollisionResultList* lpSourceResultList,
                                          CgsSceneManager::CgsCollision::CollisionResultList*       lpDestinationResultList)
{
    *lpDestinationResultList = *lpSourceResultList;
}

void PolygonSoupTesterJob::SaveResults(const CgsSceneManager::CgsCollision::CollisionResultList* lpSourceResultList,
                                       CgsSceneManager::CgsCollision::CollisionResultList*       lpDestinationResultList)
{
    *lpDestinationResultList = *lpSourceResultList;
}

// ----------------------------------------------------------------------------
// ExecuteFillTriangleCache @0x82915AE0 -- the synchronous fill arm (descriptor type 2).
// ----------------------------------------------------------------------------
void PolygonSoupTesterJob::ExecuteFillTriangleCache()
{
    FillTriangleCacheJobDesc* lpDescription = static_cast<FillTriangleCacheJobDesc*>(mpJobDescription);

    POLYGONSOUPTESTER_JOB_ASSERT(lpDescription != NULL, 144, "No job description\n");
    POLYGONSOUPTESTER_JOB_ASSERT(lpDescription->GetSpatialMapPointer() != NULL, 145, "No spacial map\n");
    POLYGONSOUPTESTER_JOB_ASSERT(lpDescription->GetResultsList() != NULL, 146, "No results list destination\n");
    POLYGONSOUPTESTER_JOB_ASSERT(lpDescription->GetTriangleListMainMemoryDestination() != NULL, 147, "No triangle list destination\n");

    const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap;
    LoadPrimitive(lpDescription->GetSpatialMapPointer(), &lpSpatialMap);

    CollisionResultList lResultsList;
    LoadResultList(lpDescription->GetResultsList(), &lResultsList);

    CgsGeometric::Triangle4* lpTriangleList;
    LoadTriangleListDestination(lpDescription->GetTriangleListMainMemoryDestination(), &lpTriangleList);

    const u16 lu16NumResults =
        FillTriangleCache(lpSpatialMap, lpDescription->GetCacheSphere(), lpTriangleList,
                          static_cast<u16>(lpDescription->GetMaxNumTriangles()), NULL);

    lResultsList.SetNumResults(lu16NumResults);
    SaveResults(&lResultsList, lpDescription->GetResultsList());
}

// ----------------------------------------------------------------------------
// ExecuteLineTest -- the streamed line arm (descriptor type 4).
//
//    "No job description\n" "No spacial map\n"
//   LoadPrimitive(desc->GetSpatialMapPointer(), &map)
//   consumer.Construct(desc->GetStream(), 0, 0)
//   command = AllocateMemory(128, 128)          (one whole aligned slot, not sizeof)
//   nearest ? (doubleSided ? NearestDS : NearestSS) : (doubleSided ? DS : SS), each as
//       while (!consumer.ReadCo(command, &index)) worker(&consumer, index, map, command)
//   consumer.Destruct()
// ----------------------------------------------------------------------------
void PolygonSoupTesterJob::ExecuteLineTest()
{
    LineWithPolySoupStreamJobDesc* lpDescription = static_cast<LineWithPolySoupStreamJobDesc*>(mpJobDescription);

    POLYGONSOUPTESTER_JOB_ASSERT(lpDescription != NULL, 427, "No job description\n");
    POLYGONSOUPTESTER_JOB_ASSERT(lpDescription->GetSpatialMapPointer() != NULL, 428, "No spacial map\n");

    const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap;
    LoadPrimitive(lpDescription->GetSpatialMapPointer(), &lpSpatialMap);

    CgsMemory::SimpleDataStreamConsumer lConsumer;
    lConsumer.Construct(lpDescription->GetStream(), NULL, 0);

    LineStreamCommand* lpCommand = static_cast<LineStreamCommand*>(AllocateMemory(128, 128));

    u32 luCommandIndex;
    if (lpDescription->GetTestNearest())
    {
        if (lpDescription->GetTestDoubleSided())
        {
            while (lConsumer.ReadCo(lpCommand, &luCommandIndex) == 0)
            {
                LineTestNearestDS(&lConsumer, luCommandIndex, lpSpatialMap, lpCommand);
            }
        }
        else
        {
            while (lConsumer.ReadCo(lpCommand, &luCommandIndex) == 0)
            {
                LineTestNearestSS(&lConsumer, luCommandIndex, lpSpatialMap, lpCommand);
            }
        }
    }
    else
    {
        if (lpDescription->GetTestDoubleSided())
        {
            while (lConsumer.ReadCo(lpCommand, &luCommandIndex) == 0)
            {
                LineTestDS(&lConsumer, luCommandIndex, lpSpatialMap, lpCommand);
            }
        }
        else
        {
            while (lConsumer.ReadCo(lpCommand, &luCommandIndex) == 0)
            {
                LineTestSS(&lConsumer, luCommandIndex, lpSpatialMap, lpCommand);
            }
        }
    }

    lConsumer.Destruct();
}

// ----------------------------------------------------------------------------
// LineTestSS / LineTestDS / LineTestNearestDS -- on the console each is the argument
// spill and a `blr`: these three arms compile to nothing in this build, so a stream run
// with either flag combination posts no result for its commands. Reproduced as shipped.
// The one live arm is LineTestNearestSS below (the only one the scene manager asks for:
// nearest, single-sided).
// ----------------------------------------------------------------------------
void PolygonSoupTesterJob::LineTestSS(CgsMemory::SimpleDataStreamConsumer* lpConsumer, u32 luResultIndex,
                                      const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap,
                                      const LineStreamCommand* lpCommand)
{
    (void)lpConsumer;
    (void)luResultIndex;
    (void)lpSpatialMap;
    (void)lpCommand;
}

void PolygonSoupTesterJob::LineTestDS(CgsMemory::SimpleDataStreamConsumer* lpConsumer, u32 luResultIndex,
                                      const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap,
                                      const LineStreamCommand* lpCommand)
{
    (void)lpConsumer;
    (void)luResultIndex;
    (void)lpSpatialMap;
    (void)lpCommand;
}

void PolygonSoupTesterJob::LineTestNearestDS(CgsMemory::SimpleDataStreamConsumer* lpConsumer, u32 luResultIndex,
                                             const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap,
                                             const LineStreamCommand* lpCommand)
{
    (void)lpConsumer;
    (void)luResultIndex;
    (void)lpSpatialMap;
    (void)lpCommand;
}

// ----------------------------------------------------------------------------
// LineTestNearestSS -- one line against the world, nearest single-sided hit.
//
//    "No spacial map\n"
//   save miAllocCursor
//   leafCache = AllocateMemory(8, 128)
//   start = line +0x00, end = line +0x10
//   RunLineQuery(map, line, &leafIndices, &numLeafIndices)
//   result  = AllocateMemory(128, 128)  -> StreamResult (16-byte header + one record)
//   scratch = AllocateMemory(112, 128)  -> one IntersectLinePolygonSoupResult
//   result.muNumResults = 0; result.maResults[0] line param = {2,2,2,2}
//   if (numLeafIndices > 0 && map->GetPolygonSoup(0)) {
//       leafCache.Construct(map->GetPolygonSoup(0), map->GetNumLeafNodes(), 0, 1)
//       for each leaf index: leaf = leafCache.Get(index)
//           if (TestLineStartEndAxisAlignedBox(leaf box, start, end)
//               && IntersectLinePolygonSoupNearestSingleSided(leaf soup, scratch, start, end)
//               && scratch.param < best.param)          (`vcmpgtfp. best, scratch`, all lanes)
//               { result.muNumResults = 1; best = scratch (14 qwords) }
//           leafCache.Release(leaf)
//   }
//   consumer.AddResult(result, index); restore miAllocCursor
//
// The hit count is set by the copy, not by a final `1.0 >= t` test (the kernel only
// reports a hit with t <= 1, so a copied record is always a real one).
// ----------------------------------------------------------------------------
void PolygonSoupTesterJob::LineTestNearestSS(CgsMemory::SimpleDataStreamConsumer* lpConsumer, u32 luResultIndex,
                                             const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap,
                                             const LineStreamCommand* lpCommand)
{
    POLYGONSOUPTESTER_JOB_ASSERT(lpSpatialMap != NULL, 523, "No spacial map\n");

    const s32 liMemoryCursor = miAllocCursor;

    CgsContainers::ReadOnlyObjectCache<CgsGeometric::PolygonSoupLeafNode>* lpLeafNodeCache =
        static_cast<CgsContainers::ReadOnlyObjectCache<CgsGeometric::PolygonSoupLeafNode>*>(
            AllocateMemory(sizeof(CgsContainers::ReadOnlyObjectCache<CgsGeometric::PolygonSoupLeafNode>), 128));

    const Vector3 lLineStart = lpCommand->mLine.GetStart();
    const Vector3 lLineEnd   = lpCommand->mLine.GetEnd();

    u16* lpaLeafNodeIndices;
    s32  liNumResults;
    RunLineQuery(lpSpatialMap, lpCommand->mLine, &lpaLeafNodeIndices, &liNumResults);

    LineWithPolySoupStreamJobDesc::StreamResult* lpResult =
        static_cast<LineWithPolySoupStreamJobDesc::StreamResult*>(
            AllocateMemory(sizeof(LineWithPolySoupStreamJobDesc::StreamResult), 128));
    CgsGeometric::IntersectLinePolygonSoupResult* lpTestResult =
        static_cast<CgsGeometric::IntersectLinePolygonSoupResult*>(
            AllocateMemory(sizeof(CgsGeometric::IntersectLinePolygonSoupResult), 128));

    lpResult->muNumResults = 0;

    CgsGeometric::IntersectLinePolygonSoupResult* lpBestIntersection = &lpResult->maResults[0];
    lpBestIntersection->mParam = rw::math::vpu::GetVecFloat_Two();

    s32 liNodeIndex;
    if (liNumResults > 0 && lpSpatialMap->GetPolygonSoup(0))
    {
        lpLeafNodeCache->Construct(lpSpatialMap->GetPolygonSoup(0), lpSpatialMap->GetNumLeafNodes(), 0, 1);

        for (liNodeIndex = 0; liNodeIndex < liNumResults; ++liNodeIndex)
        {
            const CgsGeometric::PolygonSoupLeafNode* lpLeafNode = lpLeafNodeCache->Get(lpaLeafNodeIndices[liNodeIndex]);

            if (CgsGeometric::TestLineStartEndAxisAlignedBox(lpLeafNode->mBox, lLineStart, lLineEnd).GetBool())
            {
                const CgsGeometric::PolygonSoup* lpPolygonSoup = lpLeafNode->mpPolygonSoup;

                if (CgsGeometric::IntersectLinePolygonSoupNearestSingleSided(*lpPolygonSoup, lLineStart, lLineEnd,
                                                                             lpTestResult).GetBool())
                {
                    if (lpTestResult->mParam < lpBestIntersection->mParam)
                    {
                        lpResult->muNumResults = 1;
                        *lpBestIntersection       = *lpTestResult;
                    }
                }
            }

            lpLeafNodeCache->Release(lpLeafNode);
        }
    }

    lpConsumer->AddResult(lpResult, luResultIndex);

    miAllocCursor = liMemoryCursor;
}

// ----------------------------------------------------------------------------
// RunLineQuery -- RunBoxQuery's segment twin, the same carve:
//   params = { AllocateMemory(4096,128), AllocateMemory(4096,128), 2048 }
//   saved  = miAllocCursor
//   cache  = AllocateMemory(8,128)
//   map->RunJobQuery(line, &params, out, count, cache)
//   miAllocCursor = saved
// The two query buffers stay live in the caller's arena window (one of them is the
// result array); only the node cache is scoped to the call. Local names as RunBoxQuery
// (the /Od frame slots follow the names: saved cursor 0x50(r1), node cache 0x64(r1)).
// ----------------------------------------------------------------------------
void PolygonSoupTesterJob::RunLineQuery(const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialMap,
                                        const CgsGeometric::Line&                      lrLine,
                                        u16**                                          lppaOutResults,
                                        s32*                                           lpiOutNumResults)
{
    CgsGeometric::PolygonSoupListSpatialMap::PolygonSoupJobQueryParams lParams;
    lParams.miQueryBufferSize = KI_QUERY_BUFFER_ENTRIES;
    lParams.mpaQueryBufferA   = static_cast<u16*>(AllocateMemory(KI_QUERY_BUFFER_BYTES, 128));
    lParams.mpaQueryBufferB   = static_cast<u16*>(AllocateMemory(KI_QUERY_BUFFER_BYTES, 128));

    const s32 liSavedAllocCursor = miAllocCursor;

    CgsContainers::ReadOnlyObjectCache<CgsGeometric::PolygonSoupSpacialNode>* lpSpacialNodeCache =
        static_cast<CgsContainers::ReadOnlyObjectCache<CgsGeometric::PolygonSoupSpacialNode>*>(
            AllocateMemory(static_cast<s32>(sizeof(CgsContainers::ReadOnlyObjectCache<
                                                       CgsGeometric::PolygonSoupSpacialNode>)),
                           128));

    lpSpatialMap->RunJobQuery(lrLine, &lParams, lppaOutResults, lpiOutNumResults, lpSpacialNodeCache);

    miAllocCursor = liSavedAllocCursor;
}
