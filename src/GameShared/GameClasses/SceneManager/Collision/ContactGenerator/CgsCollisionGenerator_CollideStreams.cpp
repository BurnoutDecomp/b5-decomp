// =================================================================================================
// GameShared/GameClasses/SceneManager/Collision/ContactGenerator/
// CgsCollisionGenerator_CollideStreams.cpp
//
// ⭐⭐ THE COLLIDE-STREAM FAMILY (walls leg 1, 2026-08-14) — six of the seven bodies the
// big-five #2 wave (2026-08-06) could only stub. This is the plumbing race-car WORLD contact
// generation posts into: DoRaceCarWorldContactGeneration @0x825EB140 posts one sphere-list (or
// swept-sphere-list) vs triangle-list command per live car per frame, and the three Run*
// dispatchers hand those commands to ContactGeneratorEntry.
//
//   CreateCollideSphereListWithTriangleListStream      @0x828113C8  (98)   REAL
//   CreateCollideSweptSphereListWithTriangleListStream @0x82811720  (98)   REAL
//   CreateCollideSphereListWithSphereListStream        @0x82811A78  (98)   REAL
//   AddSphereListWithTriangleListToStream              @0x82811340  (33)   REAL
//   AddSweptSphereListWithTriangleListToStream         @0x82811698  (33)   REAL
//   PrepareNewPrimitiveTestResultsList                 @0x82810798 (114)   REAL
//   RunCollideSphereListWithTriangleListStream         @0x82811550  (81)   REAL (dispatcher)
//   RunCollideSweptSphereListWithTriangleListStream    @0x828118A8  (81)   REAL (dispatcher)
//   RunCollideSphereListWithSphereListStream           @0x82811C00  (80)   REAL (dispatcher)
//
// ⭐ THE THREE Create* ARE ONE BODY. Diffed instruction-for-instruction: the only deltas are
// the assert line numbers (:1384/:1396 sphere-tri, :1567/:1579 swept, :1799/:1811 sphere-sphere).
// All three are the landed CreateLineWithTriangleListStream shape (2026-08-10) with command
// size 32 and NO result buffer (`li r5/r6, 0` into GetRequiredBufferSizes and Construct) —
// stream RESULTS go through the CollisionResultList each posted command carries, not through
// the producer's result lane.
//
// ⚠️⚠️ COMMAND SIZE WIDENS ON THIS HOST, AND THAT IS THE CONTRACT, NOT A DRIFT. The console's
// 32 == sizeof of a record holding two 4-byte-pointer list pairs; the host records widen to 48
// (static-asserted %16 against the poster's own tripwire). Poster and consumer both stride by
// the same sizeof, and these commands are runtime-carved (never serialized), so the standing
// serialized-slots rule says widen. The producer is constructed with the HOST size.
//
// ⭐ THE THREE Run* ARE THE RunLineWithTriangleListStream SHAPE (landed 2026-08-11), wiring
// ContactGeneratorEntry over descriptor types 6/14/8 — the three cases ContactGeneratorJob::
// Execute already dispatches to LOUD NAMED GATES (ExecuteSphereListWithTriangleListStream
// @0x829235C8 etc.). Landing the dispatchers with gated workers is NOT a silent drop: the
// moment a command flows, the gate names the missing kernel in the log. Divergences between
// the three, read out of the asm and reproduced:
//   * sphere-tri passes the caller's DebugRenderStreamReader through desc +0xF8; swept ditto;
//     sphere-sphere stores NULL (its DWARF Prepare takes no reader).
//   * sphere-tri brackets the AddTree site with the StartJobs perfmon (0x82811664..0x82811680);
//     swept + sphere-sphere bracket EACH batch's wiring instead (per-batch Start/Stop).
//   * none of the three writes mabUsedBatches explicitly (RunLine does); the landed
//     CreateNewBatch marks the slot itself.
//   * batch clamp is 3 on X360 for all three (`li r29, 3`).
//
//
// PrepareNewPrimitiveTestResultsList @0x82810798: most of its 114 instructions are the two
// STREAMED assert-failure messages (BasePriorityQueue::Clear + operator<< bursts); the logic is
// ~15. The console allocates the list header with `li r4, 0x10` (its 16-byte sizeof — host
// sizeof(CollisionResultList) is wider; sizeof per the project rule) and the results buffer as
// 80 * maxResults (`5*n << 4`). 80 is the per-record memory size of result type 0 (the
// meResultType byte it writes; the DWARF names a 3-row KAI_RESULT_TYPE_MEMORY_SIZE table whose
// other rows no recovered function reads yet). The streamed messages are joined to literals per
// this tree's CGS_ASSERT convention (the DataStreamCommandPoster::End precedent).
// =================================================================================================

#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator.h"

// ARTIST's __FILE__ of CgsCollisionGenerator.cpp (0x820DAE68): the asserts of this file's functions read it.
#define CGS_ARTIST_COLLIDESTREAMS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\collision\\ContactGenerator/CgsCollisionGenerator.cpp"

#include "GameShared/GameClasses/Core/CgsAssert.h"                                 // CGS_ASSERT
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"          // PerfMonCpu::Start/StopMonitor
#include "GameShared/GameClasses/Development/CgsStrStream.h"                       // CgsDev::StrStream (the streamed asserts)
#include "GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamProducer.h"  // SimpleDataStreamProducer
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h" // CollisionResultList / CollisionResult
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsSphereList.h"
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsSweptSphereList.h"
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsTriangleList.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsSphereListWithTriangleListJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsSweptSphereListWithTriangleListJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsSphereListWithSphereListJobDesc.h"
#include "GameShared/GameClasses/System/CgsHardwareInit.h"

#include "rw/core/stdc/util.h"            // rw::core::stdc::Min (the Run*Stream job count)
#include "SDKs/EATech/eajobs/job.h"        // EA::Jobs::Job
#include "SDKs/EATech/eajobs/job_scheduler.h"
#include "SDKs/EATech/eajobs/job_types.h"  // EA::Jobs::Param / JOB_ENVIRONMENT_LOCAL

// The contact-generator job entry every collide-stream batch is wired to
// (GameShared/Jobs/ContactGenerator/ContactGenerator.cpp; X360 0x82920F10).
void ContactGeneratorEntry(EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param);

namespace CgsSceneManager
{
namespace CgsCollision
{
    // Per-record memory size of result type 0 (primitive-test results) -- the `5*n << 4`
    // multiplier at 0x828108A0..0x828108A8. DWARF: KAI_RESULT_TYPE_MEMORY_SIZE[0]
    // (CgsCollisionResultList.h:39; the table's other rows are unread by any recovered
    // function, so only this row is named).
    static const s32 KI_PRIMITIVE_TEST_RESULT_MEMORY_SIZE = 80;

    // =============================================================================================
    // PrepareNewPrimitiveTestResultsList 0x82810798 (the export is cut at ...ResultsLi) -- DWARF
    // CgsCollisionGenerator.h:163 `uint16_t PrepareNewPrimitiveTestResultsList(uint16_t, uint32_t, uint16_t)`; no DWARF
    // entry for the body, the shape is ARTIST's:
    //   index = mu16NumUsedResultLists++              (lhz / sth at +0x123BC; the count is stored before the assert)
    //   assert count <= 200                           "Ran out of result lists" (plain, :251)
    //   header = allocator.Malloc(16)  -> mapCollisionResultLists[index]   (stwx before the null test)
    //   assert header != 0                            streamed "Failed to allocate memory for collision results list" (:254)
    //   results = allocator.Malloc(80 * maxResults)
    //   assert results != 0                           streamed "...containing " << maxResults << " collisions" (:257)
    //   the header's six fields are written through the array slot, reloaded after the asserts (`lwzx`), return index.
    // The asserts read the CgsCollisionGenerator.cpp path (0x820DAE68) with the lines above.
    // =============================================================================================
    u16 BaseCollisionGenerator::PrepareNewPrimitiveTestResultsList(u16 lu16MaxResults,
                                                                   u32 lu32UserTagA,
                                                                   u16 lu16UserTagB)
    {
        const u16 lu16Index = mu16NumUsedResultLists++;
        CGS_ASSERT_AT(mu16NumUsedResultLists <= KU16_MAX_NUM_RESULT_LISTS, "Ran out of result lists",
                      CGS_ARTIST_COLLIDESTREAMS_FILE, 251);                                  // :251

        mapCollisionResultLists[lu16Index] = static_cast<CollisionResultList*>(
            mCollisionResultsAllocator.Malloc(sizeof(CollisionResultList)));                 // li r4, 0x10 (console sizeof)
        CGS_ASSERT_STREAM_AT(mapCollisionResultLists[lu16Index] != 0,
                             "Failed to allocate memory for collision results list",
                             CGS_ARTIST_COLLIDESTREAMS_FILE, 254);                           // :254

        void* lpResults = mCollisionResultsAllocator.Malloc(
            KI_PRIMITIVE_TEST_RESULT_MEMORY_SIZE * static_cast<s32>(lu16MaxResults));        // 5*n << 4
        CGS_ASSERT_STREAM_AT(lpResults != 0,
                             "Failed to allocate memory for collision result containing " << lu16MaxResults << " collisions",
                             CGS_ARTIST_COLLIDESTREAMS_FILE, 257);                           // :257

        CollisionResultList* lpList = mapCollisionResultLists[lu16Index];                    // lwzx after the asserts
        lpList->mpResults         = static_cast<CollisionResult*>(lpResults);                // stw  +0x00
        lpList->mu32UserTagA      = lu32UserTagA;                                            // stw  +0x04
        lpList->mu16UserTagB      = lu16UserTagB;                                            // sth  +0x08
        lpList->mu16MaxNumResults = lu16MaxResults;                                          // sth  +0x0A
        lpList->mu16NumResults    = 0;                                                       // sth  +0x0C
        lpList->meResultType      = 0;                                                       // stb  +0x0E

        return lu16Index;
    }

    // =============================================================================================
    // AddSphereListWithTriangleListToStream @0x82811340 (33) — allocate the result list, build
    // the StreamCommand, post it. The console copies each list as one 8-byte {ptr,count} `ld`;
    // the host copies the same pair through the named structs. Returns the result-list index
    // (`mr r3, r29`).
    // =============================================================================================
    u16 BaseCollisionGenerator::AddSphereListWithTriangleListToStream(
        const SphereList* lpSphereList, const TriangleList* lpTriangleList,
        u16 lu16MaxResults, f32 lfPadding, u32 lu32UserTagA, u16 lu16UserTagB,
        CgsMemory::SimpleDataStreamProducer* lpProducer)
    {
        const u16 lu16ResultListIndex =
            PrepareNewPrimitiveTestResultsList(lu16MaxResults, lu32UserTagA, lu16UserTagB);

        SphereListWithTriangleListStreamJobDesc::StreamCommand lCommand;
        lCommand.mSphereList  = *lpSphereList;                                     // ld r11, 0(r28) / std
        lCommand.mTriList     = *lpTriangleList;                                   // ld r11, 0(r27) / std
        lCommand.mfPadding    = lfPadding;                                         // stfs f31
        lCommand.mpResultList =
            mapCollisionResultLists[lu16ResultListIndex];          // clrlwi 16 + mapCollisionResultLists[i]

        lpProducer->AddCommand(&lCommand);   // the inlined producer AddCommand (poster + count store)

        return lu16ResultListIndex;
    }

    // =============================================================================================
    // AddSweptSphereListWithTriangleListToStream @0x82811698 (33) — byte-identical to the sphere
    // sibling over a SweptSphereList (diffed; only the list type differs at the call sites).
    // =============================================================================================
    u16 BaseCollisionGenerator::AddSweptSphereListWithTriangleListToStream(
        const SweptSphereList* lpSweptSphereList, const TriangleList* lpTriangleList,
        u16 lu16MaxResults, f32 lfPadding, u32 lu32UserTagA, u16 lu16UserTagB,
        CgsMemory::SimpleDataStreamProducer* lpProducer)
    {
        const u16 lu16ResultListIndex =
            PrepareNewPrimitiveTestResultsList(lu16MaxResults, lu32UserTagA, lu16UserTagB);

        SweptSphereListWithTriangleListStreamJobDesc::StreamCommand lCommand;
        lCommand.mSphereList  = *lpSweptSphereList;
        lCommand.mTriList     = *lpTriangleList;
        lCommand.mfPadding    = lfPadding;
        lCommand.mpResultList =
            mapCollisionResultLists[lu16ResultListIndex];

        lpProducer->AddCommand(&lCommand);

        return lu16ResultListIndex;
    }

    // =============================================================================================
    // ⭐ AddSphereListWithSphereListToStream @0x828119F0 (33) — LANDED 2026-08-19 (wave Q7,
    // cluster `carcar`). The third poster of the family, and the one the car-vs-car leg needs:
    // VehicleManager::DoCarCarContactGeneration posts ONE of these per overlapping car pair per
    // frame, into the producer StartVehicleContactGeneration seats in mpSphereSphereStreamProducer.
    //
    // ⚠️ OUT-OF-OWNERSHIP EDIT (reported): this file belongs to the `pairlist` cluster this wave;
    // `carcar` added this body + its declaration in CgsCollisionGenerator.h because its own body
    // cannot exist without them and no other Q7 cluster is scoped to the poster.
    //
    // Instruction-for-instruction the SAME BODY as the two siblings above — diffed against the
    // raw asm, which is why it is written in exactly their shape:
    //     0x82811A20  PrepareNewPrimitiveTestResultsList(maxResults, userTagA, userTagB) -> r29
    //     0x82811A24  ld r11,0(r28) / std -> command sphere list A   (the console's one 8-byte
    //     0x82811A3C  ld r11,0(r27) / std -> command sphere list B    {ptr,count} copy each)
    //     0x82811A30  stfs f31             -> command padding
    //     0x82811A44  mapCollisionResultLists[(u16)r29] -> command result list
    //     0x82811A58  DataStreamCommandPoster::AddCommand(producer+0x80, &command)
    //     0x82811A64  stw r3, 0x104(producer)  (the poster's own command-count store — inside
    //                 SimpleDataStreamProducer::AddCommand on the host, same as the siblings)
    //     return the result-list index (`mr r3, r29`)
    // =============================================================================================
    u16 BaseCollisionGenerator::AddSphereListWithSphereListToStream(
        const SphereList* lpSphereListA, const SphereList* lpSphereListB,
        u16 lu16MaxResults, f32 lfPadding, u32 lu32UserTagA, u16 lu16UserTagB,
        CgsMemory::SimpleDataStreamProducer* lpProducer)
    {
        const u16 lu16ResultListIndex =
            PrepareNewPrimitiveTestResultsList(lu16MaxResults, lu32UserTagA, lu16UserTagB);

        SphereListWithSphereListStreamJobDesc::StreamCommand lCommand;
        lCommand.mSphereListA = *lpSphereListA;
        lCommand.mSphereListB = *lpSphereListB;
        lCommand.mfPadding    = lfPadding;
        lCommand.mpResultList =
            mapCollisionResultLists[lu16ResultListIndex];

        lpProducer->AddCommand(&lCommand);

        return lu16ResultListIndex;
    }

    // CreateCollideSphereListWithTriangleListStream, DWARF CgsCollisionGenerator.cpp (liOrigAlignment, lpStreamProducer, liCommandBufferSize / liResultBufferSize,
    // lpCommandBuffer; the streamed asserts :1384 / :1396 are ARTIST's lines). ARTIST 0x828113C8: 32-byte commands (the 16-aligned
    // StreamCommand's size), no result lane (`li r5,0 ; li r6,0` into GetRequiredBufferSizes, three zeros into Construct).
    CgsMemory::SimpleDataStreamProducer*
    BaseCollisionGenerator::CreateCollideSphereListWithTriangleListStream(s32 liMaxTests)
    {
        const s32 liOrigAlignment = mCollisionResultsAllocator.GetAlignment();
        mCollisionResultsAllocator.SetAlignment(128);

        CgsMemory::SimpleDataStreamProducer* lpStreamProducer =
            static_cast<CgsMemory::SimpleDataStreamProducer*>(
                mCollisionResultsAllocator.Malloc(sizeof(CgsMemory::SimpleDataStreamProducer)));
        CGS_ASSERT_STREAM_AT(lpStreamProducer != 0, "Failed to allocate stream producer\n",
                             CGS_ARTIST_COLLIDESTREAMS_FILE, 1384);

        s32 liCommandBufferSize;
        s32 liResultBufferSize;
        CgsMemory::SimpleDataStreamProducer::GetRequiredBufferSizes(
            liMaxTests, static_cast<s32>(sizeof(SphereListWithTriangleListStreamJobDesc::StreamCommand)), 0, 0, &liCommandBufferSize, &liResultBufferSize);

        void* lpCommandBuffer = mCollisionResultsAllocator.Malloc(liCommandBufferSize);
        CGS_ASSERT_STREAM_AT(lpCommandBuffer != 0, "Failed to allocate stream buffers\n",
                             CGS_ARTIST_COLLIDESTREAMS_FILE, 1396);

        lpStreamProducer->Construct(liMaxTests, static_cast<s32>(sizeof(SphereListWithTriangleListStreamJobDesc::StreamCommand)), lpCommandBuffer, 0, 0, 0);

        mCollisionResultsAllocator.SetAlignment(liOrigAlignment);
        return lpStreamProducer;
    }

    // CreateCollideSweptSphereListWithTriangleListStream, DWARF CgsCollisionGenerator.cpp (liOrigAlignment, lpStreamProducer, liCommandBufferSize / liResultBufferSize,
    // lpCommandBuffer; the streamed asserts :1567 / :1579 are ARTIST's lines). ARTIST 0x82811720: 32-byte commands (the 16-aligned
    // StreamCommand's size), no result lane (`li r5,0 ; li r6,0` into GetRequiredBufferSizes, three zeros into Construct).
    CgsMemory::SimpleDataStreamProducer*
    BaseCollisionGenerator::CreateCollideSweptSphereListWithTriangleListStream(s32 liMaxTests)
    {
        const s32 liOrigAlignment = mCollisionResultsAllocator.GetAlignment();
        mCollisionResultsAllocator.SetAlignment(128);

        CgsMemory::SimpleDataStreamProducer* lpStreamProducer =
            static_cast<CgsMemory::SimpleDataStreamProducer*>(
                mCollisionResultsAllocator.Malloc(sizeof(CgsMemory::SimpleDataStreamProducer)));
        CGS_ASSERT_STREAM_AT(lpStreamProducer != 0, "Failed to allocate stream producer\n",
                             CGS_ARTIST_COLLIDESTREAMS_FILE, 1567);

        s32 liCommandBufferSize;
        s32 liResultBufferSize;
        CgsMemory::SimpleDataStreamProducer::GetRequiredBufferSizes(
            liMaxTests, static_cast<s32>(sizeof(SweptSphereListWithTriangleListStreamJobDesc::StreamCommand)), 0, 0, &liCommandBufferSize, &liResultBufferSize);

        void* lpCommandBuffer = mCollisionResultsAllocator.Malloc(liCommandBufferSize);
        CGS_ASSERT_STREAM_AT(lpCommandBuffer != 0, "Failed to allocate stream buffers\n",
                             CGS_ARTIST_COLLIDESTREAMS_FILE, 1579);

        lpStreamProducer->Construct(liMaxTests, static_cast<s32>(sizeof(SweptSphereListWithTriangleListStreamJobDesc::StreamCommand)), lpCommandBuffer, 0, 0, 0);

        mCollisionResultsAllocator.SetAlignment(liOrigAlignment);
        return lpStreamProducer;
    }

    // CreateCollideSphereListWithSphereListStream, DWARF CgsCollisionGenerator.cpp (liOrigAlignment, lpStreamProducer, liCommandBufferSize / liResultBufferSize,
    // lpCommandBuffer; the streamed asserts :1799 / :1811 are ARTIST's lines). ARTIST 0x82811A78: 32-byte commands (the 16-aligned
    // StreamCommand's size), no result lane (`li r5,0 ; li r6,0` into GetRequiredBufferSizes, three zeros into Construct).
    CgsMemory::SimpleDataStreamProducer*
    BaseCollisionGenerator::CreateCollideSphereListWithSphereListStream(s32 liMaxTests)
    {
        const s32 liOrigAlignment = mCollisionResultsAllocator.GetAlignment();
        mCollisionResultsAllocator.SetAlignment(128);

        CgsMemory::SimpleDataStreamProducer* lpStreamProducer =
            static_cast<CgsMemory::SimpleDataStreamProducer*>(
                mCollisionResultsAllocator.Malloc(sizeof(CgsMemory::SimpleDataStreamProducer)));
        CGS_ASSERT_STREAM_AT(lpStreamProducer != 0, "Failed to allocate stream producer\n",
                             CGS_ARTIST_COLLIDESTREAMS_FILE, 1799);

        s32 liCommandBufferSize;
        s32 liResultBufferSize;
        CgsMemory::SimpleDataStreamProducer::GetRequiredBufferSizes(
            liMaxTests, static_cast<s32>(sizeof(SphereListWithSphereListStreamJobDesc::StreamCommand)), 0, 0, &liCommandBufferSize, &liResultBufferSize);

        void* lpCommandBuffer = mCollisionResultsAllocator.Malloc(liCommandBufferSize);
        CGS_ASSERT_STREAM_AT(lpCommandBuffer != 0, "Failed to allocate stream buffers\n",
                             CGS_ARTIST_COLLIDESTREAMS_FILE, 1811);

        lpStreamProducer->Construct(liMaxTests, static_cast<s32>(sizeof(SphereListWithSphereListStreamJobDesc::StreamCommand)), lpCommandBuffer, 0, 0, 0);

        mCollisionResultsAllocator.SetAlignment(liOrigAlignment);
        return lpStreamProducer;
    }

    // RunCollideSphereListWithTriangleListStream, DWARF CgsCollisionGenerator.cpp:1424 (liNumJobs :1436, lpNULLJob :1444, liJobIndex :1447,
    // lu16BatchIndex :1451); PS3 statements: :1427 empty stream returns, :1452 CreateNewBatch, :1453 the batch's
    // PrepareSphereListWithTriangleListStream, :1455 DependsOn(SetupJob()), then :1458 StartMonitor, :1459 AddTree, :1460 StopMonitor around
    // the tree alone. ARTIST 0x82811550.
    EA::Jobs::Job*
    BaseCollisionGenerator::RunCollideSphereListWithTriangleListStream(
        CgsMemory::SimpleDataStreamProducer* lpStream,
        CgsDev::DebugRenderStreamReader*     lpDebugStream)
    {
        if (lpStream->GetNumCommands() == 0)
            return 0;

        const s32 liNumJobs = rw::core::stdc::Min(3, lpStream->GetNumCommands());
        EA::Jobs::Job* lpNULLJob = AllocateJob();
        for (s32 liJobIndex = 0; liJobIndex < liNumJobs; ++liJobIndex)
        {
            const u16 lu16BatchIndex = CreateNewBatch();
            maCollisionBatches[lu16BatchIndex].PrepareSphereListWithTriangleListStream(lpStream, lpDebugStream);

            lpNULLJob->DependsOn(*maCollisionBatches[lu16BatchIndex].SetupJob(), EA::Jobs::Event::EVENT_WHEN_JOB_END);
        }

        CgsDev::PerfMonCpu::StartMonitor(_miStartJobsPerfMon);
        CgsSystem::JobManager()->AddTree(*lpNULLJob);
        CgsDev::PerfMonCpu::StopMonitor(_miStartJobsPerfMon);
        return lpNULLJob;
    }

    // RunCollideSweptSphereListWithTriangleListStream, DWARF CgsCollisionGenerator.cpp:1607 (liNumJobs :1619, lpNULLJob :1625, liJobIndex :1628,
    // lu16BatchIndex :1632); PS3 statements: :1633 CreateNewBatch, :1634 the batch's PrepareSweptSphereListWithTriangleListStream, :1636
    // StartMonitor, :1637 DependsOn(SetupJob()), :1638 StopMonitor, :1641 AddTree. ARTIST 0x828118A8.
    EA::Jobs::Job*
    BaseCollisionGenerator::RunCollideSweptSphereListWithTriangleListStream(
        CgsMemory::SimpleDataStreamProducer* lpStream,
        CgsDev::DebugRenderStreamReader*     lpDebugStream)
    {
        if (lpStream->GetNumCommands() == 0)
            return 0;

        const s32 liNumJobs = rw::core::stdc::Min(3, lpStream->GetNumCommands());
        EA::Jobs::Job* lpNULLJob = AllocateJob();
        for (s32 liJobIndex = 0; liJobIndex < liNumJobs; ++liJobIndex)
        {
            const u16 lu16BatchIndex = CreateNewBatch();
            maCollisionBatches[lu16BatchIndex].PrepareSweptSphereListWithTriangleListStream(lpStream, lpDebugStream);

            CgsDev::PerfMonCpu::StartMonitor(_miStartJobsPerfMon);
            lpNULLJob->DependsOn(*maCollisionBatches[lu16BatchIndex].SetupJob(), EA::Jobs::Event::EVENT_WHEN_JOB_END);
            CgsDev::PerfMonCpu::StopMonitor(_miStartJobsPerfMon);
        }

        CgsSystem::JobManager()->AddTree(*lpNULLJob);
        return lpNULLJob;
    }

    // RunCollideSphereListWithSphereListStream, DWARF CgsCollisionGenerator.cpp:1838 (liNumJobs :1850, lpNULLJob :1855, liJobIndex :1858,
    // lu16BatchIndex :1862); PS3 statements: :1863 CreateNewBatch, :1864 the batch's PrepareSphereListWithSphereListStream, :1866 StartMonitor,
    // :1867 DependsOn(SetupJob()), :1868 StopMonitor, :1871 AddTree. ARTIST 0x82811C00.
    EA::Jobs::Job*
    BaseCollisionGenerator::RunCollideSphereListWithSphereListStream(
        CgsMemory::SimpleDataStreamProducer* lpStream)
    {
        if (lpStream->GetNumCommands() == 0)
            return 0;

        const s32 liNumJobs = rw::core::stdc::Min(3, lpStream->GetNumCommands());
        EA::Jobs::Job* lpNULLJob = AllocateJob();
        for (s32 liJobIndex = 0; liJobIndex < liNumJobs; ++liJobIndex)
        {
            const u16 lu16BatchIndex = CreateNewBatch();
            maCollisionBatches[lu16BatchIndex].PrepareSphereListWithSphereListStream(lpStream);

            CgsDev::PerfMonCpu::StartMonitor(_miStartJobsPerfMon);
            lpNULLJob->DependsOn(*maCollisionBatches[lu16BatchIndex].SetupJob(), EA::Jobs::Event::EVENT_WHEN_JOB_END);
            CgsDev::PerfMonCpu::StopMonitor(_miStartJobsPerfMon);
        }

        CgsSystem::JobManager()->AddTree(*lpNULLJob);
        return lpNULLJob;
    }
}
}

#undef CGS_ARTIST_COLLIDESTREAMS_FILE
