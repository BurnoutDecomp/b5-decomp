// =================================================================================================
// GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator_LineStream.cpp
//
// ⭐ THE FLOOR OF THE VEHICLE TRACTION-LINE CHAIN (ground wave, 2026-08-10).
//   BaseCollisionGenerator::CreateLineWithTriangleListStream @0x82810B98 (96 insns)  -- REAL
//   BaseCollisionGenerator::RunLineWithTriangleListStream    @0x82810E80 (90 insns)
//
// A Burnout car does not rest on contacts -- contacts are the body-shell/crash path. It rests on
// TRACTION LINE TESTS, and this producer is the stream those tests are posted into:
//   DoVehicleTractionLineAllocations -> CreateLineWithTriangleListStream -> mpTractionLineStream-
//   Producer; AddRaceCarTractionLineTests posts one 176-byte command per live car; RunTraction-
//   LineTestJobs -> RunLineWithTriangleListStream -> the job tree; EndVehicleTractionLineTests
//   harvests 192-byte results and feeds RaceCarPhysics::AddTractionPoint.
//
// The native dispatchers submit the existing PolygonSoupTester and ContactGenerator
// workers through the hardware job scheduler. ARTIST 0x82810D38 and 0x82810E80.

#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator.h"

#include "GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamProducer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"          // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h" // CgsDev::StrStream (the streamed asserts)

#include "rw/core/stdc/util.h"                          // rw::core::stdc::Min (the Run*Stream job count)
#include "SDKs/EATech/eajobs/job.h"                         // EA::Jobs::Job (return type)
#include "SDKs/EATech/eajobs/job_types.h"                   // EA::Jobs::Param / JOB_ENVIRONMENT_LOCAL
#include "SDKs/EATech/eajobs/job_scheduler.h"
#include "GameShared/GameClasses/System/CgsHardwareInit.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // PerfMonCpu::Start/StopMonitor
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsFillTriangleCacheStreamJobDesc.h" // the descriptor RunFillTriangleCacheStream prepares
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsLineWithTriangleListStreamJobDesc.h" // the descriptor RunLineWithTriangleListStream prepares
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsLineWithPolySoupListJobDesc.h"
#include "GameShared/GameClasses/Geometric/Intersection/CgsPolygonSoupTests.h"   // IntersectLinePolygonSoupResult (the stream's 112-byte record)

// ARTIST's __FILE__ of CgsCollisionGenerator.cpp (0x820DAE68): the asserts of this file's Create* functions read it.
#define CGS_ARTIST_LINESTREAM_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\collision\\ContactGenerator/CgsCollisionGenerator.cpp"

// The polygon-soup tester job entry every fill batch is wired to
// (GameShared/Jobs/PolygonSoupTester/PolygonSoupTester.cpp; X360 rodata PolygonSoupTesterEntry).
void PolygonSoupTesterEntry(EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param);

namespace CgsSceneManager
{
namespace CgsCollision
{
    // The stream's fixed record geometry, read out of the X360 asm at 0x82810C5C..0x82810D1C
    // (`li r4, 0xB0` / `li r6, 0xC0` into GetRequiredBufferSizes, then `li r5, 0xB0` / `li r8, 0xC0`
    // into Construct). Both are DATA-LAYOUT constants of the line-test command/result records, not
    // sizeofs of any type this tree homes yet, so they are named here rather than derived:
    //   command 176 bytes: 4x Vector4 line START (+0x00) | 4x Vector4 line END (+0x50) |
    //                      Triangle4* (+0xA0) | s32 numTriangles (+0xA4) | s32 numLines (+0xA8)
    //                      -- the seats AddRaceCarTractionLineTests @0x825E9640 writes.
    //   result 192 bytes:  4x Vector4 hit POSITION (+0x00) | 4x Vector4 hit NORMAL (+0x50) |
    //                      4x u32 surface tag (+0xA0) | 4x u8 hit flag (+0xB4)
    //                      -- the seats ReadRaceCarTractionLineTestResults @0x82618058 reads.
    static const s32 KI_LINE_STREAM_COMMAND_SIZE = 176;
    static const s32 KI_LINE_STREAM_RESULT_SIZE  = 192;

    // The line-vs-soup stream's 32-byte command (`li r4,0x20` at 0x828110C4) and the 16-byte header of each result block
    // (`addi r24,r11,0x10` at 0x828110B4); the 112-byte record is IntersectLinePolygonSoupResult.
    static const s32 KI_LINE_POLYSOUP_COMMAND_SIZE       = 32;
    static const s32 KI_LINE_POLYSOUP_RESULT_HEADER_SIZE = 16;

    // CreateLineWithTriangleListStream, DWARF CgsCollisionGenerator.cpp:524 (liOrigAlignment :527, lpStreamProducer :531,
    // liCommandBufferSize / liResultBufferSize :535 / :536, lpCommandBuffer :544, lpResultBuffer :545; the streamed asserts
    // :533 / :550 are ARTIST's lines at 0x82810C54 / 0x82810CF8). ARTIST 0x82810B98.
    CgsMemory::SimpleDataStreamProducer*
    BaseCollisionGenerator::CreateLineWithTriangleListStream(s32 liNumLineTests)
    {
        const s32 liOrigAlignment = mCollisionResultsAllocator.GetAlignment();
        mCollisionResultsAllocator.SetAlignment(128);

        CgsMemory::SimpleDataStreamProducer* lpStreamProducer =
            static_cast<CgsMemory::SimpleDataStreamProducer*>(
                mCollisionResultsAllocator.Malloc(sizeof(CgsMemory::SimpleDataStreamProducer)));
        CGS_ASSERT_STREAM_AT(lpStreamProducer != 0, "Failed to allocate stream producer\n",
                             CGS_ARTIST_LINESTREAM_FILE, 533);

        s32 liCommandBufferSize;
        s32 liResultBufferSize;
        CgsMemory::SimpleDataStreamProducer::GetRequiredBufferSizes(
            liNumLineTests, KI_LINE_STREAM_COMMAND_SIZE, liNumLineTests, KI_LINE_STREAM_RESULT_SIZE, &liCommandBufferSize, &liResultBufferSize);

        void* lpCommandBuffer = mCollisionResultsAllocator.Malloc(liCommandBufferSize);
        void* lpResultBuffer = mCollisionResultsAllocator.Malloc(liResultBufferSize);
        CGS_ASSERT_STREAM_AT(lpCommandBuffer != 0 && lpResultBuffer != 0, "Failed to allocate stream buffers\n",
                             CGS_ARTIST_LINESTREAM_FILE, 550);

        lpStreamProducer->Construct(liNumLineTests, KI_LINE_STREAM_COMMAND_SIZE, lpCommandBuffer, liNumLineTests, KI_LINE_STREAM_RESULT_SIZE, lpResultBuffer);

        mCollisionResultsAllocator.SetAlignment(liOrigAlignment);
        return lpStreamProducer;
    }

    // CreateCollideLineAgainstPolySoupStream, DWARF CgsCollisionGenerator.cpp:686 (liOrigAlignment :689, lpStreamProducer :693,
    // liCommandBufferSize / liResultBufferSize :697 / :698, liResultSize :701, lpCommandBuffer :709, lpResultBuffer :710; the
    // streamed asserts :695 / :715 are ARTIST's lines at 0x8281109C / 0x82811148). ARTIST 0x82810FE8: one 32-byte command per line
    // and a result block of a 16-byte header plus liMaxResultsPerLine 112-byte records (`mulli r11,r20,0x70 ; addi r24,r11,0x10`,
    // computed after the first assert).
    CgsMemory::SimpleDataStreamProducer*
    BaseCollisionGenerator::CreateCollideLineAgainstPolySoupStream(s32 liNumLines, s32 liMaxResultsPerLine)
    {
        const s32 liOrigAlignment = mCollisionResultsAllocator.GetAlignment();
        mCollisionResultsAllocator.SetAlignment(128);

        CgsMemory::SimpleDataStreamProducer* lpStreamProducer =
            static_cast<CgsMemory::SimpleDataStreamProducer*>(
                mCollisionResultsAllocator.Malloc(sizeof(CgsMemory::SimpleDataStreamProducer)));
        CGS_ASSERT_STREAM_AT(lpStreamProducer != 0, "Failed to allocate stream producer\n",
                             CGS_ARTIST_LINESTREAM_FILE, 695);

        s32 liCommandBufferSize;
        s32 liResultBufferSize;
        const s32 liResultSize = liMaxResultsPerLine * static_cast<s32>(sizeof(CgsGeometric::IntersectLinePolygonSoupResult))
                               + KI_LINE_POLYSOUP_RESULT_HEADER_SIZE;
        CgsMemory::SimpleDataStreamProducer::GetRequiredBufferSizes(
            liNumLines, KI_LINE_POLYSOUP_COMMAND_SIZE, liNumLines, liResultSize,
            &liCommandBufferSize, &liResultBufferSize);

        void* lpCommandBuffer = mCollisionResultsAllocator.Malloc(liCommandBufferSize);
        void* lpResultBuffer = mCollisionResultsAllocator.Malloc(liResultBufferSize);
        CGS_ASSERT_STREAM_AT(lpCommandBuffer != 0 && lpResultBuffer != 0, "Failed to allocate stream buffers\n",
                             CGS_ARTIST_LINESTREAM_FILE, 715);

        lpStreamProducer->Construct(liNumLines, KI_LINE_POLYSOUP_COMMAND_SIZE, lpCommandBuffer,
                                    liNumLines, liResultSize, lpResultBuffer);

        mCollisionResultsAllocator.SetAlignment(liOrigAlignment);
        return lpStreamProducer;
    }

    // RunCollideLineAgainstPolySoupStream, DWARF CgsCollisionGenerator.cpp:743 (liNumJobs :755, lpNULLJob :761, liJobIndex :766,
    // lu16BatchIndex :770, lpNewJob :774, _lbWakeThreads :785); PS3 statements: :746 empty stream returns, :771 CreateNewBatch, :772 the batch's
    // PrepareLineWithPolySoupStream, :774 lpNewJob = SetupPolySoupJob(), :775 DependsOn, then StartMonitor / AddTree / StopMonitor, the wake-threads
    // test and the root job's WaitOn. ARTIST 0x82811198.
    EA::Jobs::Job* BaseCollisionGenerator::RunCollideLineAgainstPolySoupStream(
        const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialData,
        CgsMemory::SimpleDataStreamProducer* lpStream,
        s32 liMaxResultsPerLine, bool lbTestNearest, bool lbTestDoubleSided)
    {
        if (lpStream->GetNumCommands() == 0)
            return 0;

        const s32 liNumJobs = rw::core::stdc::Min(3, lpStream->GetNumCommands());
        EA::Jobs::Job* lpNULLJob = AllocateJob();
        for (s32 liJobIndex = 0; liJobIndex < liNumJobs; ++liJobIndex)
        {
            const u16 lu16BatchIndex = CreateNewBatch();
            maCollisionBatches[lu16BatchIndex].PrepareLineWithPolySoupStream(
                lpSpatialData, lpStream, liMaxResultsPerLine, lbTestNearest, lbTestDoubleSided);

            EA::Jobs::Job* lpNewJob = maCollisionBatches[lu16BatchIndex].SetupPolySoupJob();
            lpNULLJob->DependsOn(*lpNewJob, EA::Jobs::Event::EVENT_WHEN_JOB_END);
            mabUsedBatches[lu16BatchIndex] = false;   // ARTIST stores 0 to the batch's used flag here (stbx r28,r11,r25 at 0x828112CC)
        }

        CgsDev::PerfMonCpu::StartMonitor(_miStartJobsPerfMon);
        EA::Jobs::JobScheduler* lpScheduler = CgsSystem::JobManager();
        lpScheduler->AddTree(*lpNULLJob);
        CgsDev::PerfMonCpu::StopMonitor(_miStartJobsPerfMon);

        // ARTIST loads the writable debug flag at 0x83011F10.
        static volatile bool _lbWakeThreads;
        if (_lbWakeThreads)
            lpScheduler->WakeThreads(EA::Jobs::JOB_ENVIRONMENT_LOCAL);
        lpNULLJob->WaitOn();
        return lpNULLJob;
    }

    // RunFillTriangleCacheStream, DWARF CgsCollisionGenerator.cpp:578 (liNumJobs :590, lpNULLJob :595, liJobIndex :598, lu16BatchIndex :602);
    // PS3 statements: :603 CreateNewBatch, :604 the batch's PrepareFillTriangleCacheStream, :606 StartMonitor, :607 DependsOn(SetupPolySoupJob()),
    // :608 StopMonitor, :611 AddTree. ARTIST 0x82810D38.
    EA::Jobs::Job* BaseCollisionGenerator::RunFillTriangleCacheStream(
        const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialData,
        CgsMemory::SimpleDataStreamProducer* lpStream)
    {
        if (lpStream->GetNumCommands() == 0)
            return 0;

        const s32 liNumJobs = rw::core::stdc::Min(3, lpStream->GetNumCommands());
        EA::Jobs::Job* lpNULLJob = AllocateJob();
        for (s32 liJobIndex = 0; liJobIndex < liNumJobs; ++liJobIndex)
        {
            const u16 lu16BatchIndex = CreateNewBatch();
            maCollisionBatches[lu16BatchIndex].PrepareFillTriangleCacheStream(lpSpatialData, lpStream);

            CgsDev::PerfMonCpu::StartMonitor(_miStartJobsPerfMon);
            lpNULLJob->DependsOn(*maCollisionBatches[lu16BatchIndex].SetupPolySoupJob(), EA::Jobs::Event::EVENT_WHEN_JOB_END);
            CgsDev::PerfMonCpu::StopMonitor(_miStartJobsPerfMon);
        }

        CgsSystem::JobManager()->AddTree(*lpNULLJob);
        return lpNULLJob;
    }

    // RunLineWithTriangleListStream, DWARF CgsCollisionGenerator.cpp:631 (liNumJobs :645, lpNULLJob :651, liJobIndex :654, lu16BatchIndex :657,
    // lpNewJob :661); the assert is ARTIST's :633 (li r5,0x279 at 0x82810EA8). PS3 statements: :659 the batch's
    // PreparepLineWithTriangleListStream, :661 lpNewJob = SetupJob(), :662 DependsOn, :664 the batch's used flag, :668 AddTree. ARTIST 0x82810E80.
    EA::Jobs::Job* BaseCollisionGenerator::RunLineWithTriangleListStream(
        CgsMemory::SimpleDataStreamProducer* lpStream)
    {
        CGS_ASSERT_AT(lpStream != 0, "lpStream != NULL", CGS_ARTIST_LINESTREAM_FILE, 633);
        if (lpStream->GetNumCommands() == 0)
            return 0;

        const s32 liNumJobs = rw::core::stdc::Min(3, lpStream->GetNumCommands());
        EA::Jobs::Job* lpNULLJob = AllocateJob();
        for (s32 liJobIndex = 0; liJobIndex < liNumJobs; ++liJobIndex)
        {
            const u16 lu16BatchIndex = CreateNewBatch();
            maCollisionBatches[lu16BatchIndex].PreparepLineWithTriangleListStream(lpStream);

            EA::Jobs::Job* lpNewJob = maCollisionBatches[lu16BatchIndex].SetupJob();
            lpNULLJob->DependsOn(*lpNewJob, EA::Jobs::Event::EVENT_WHEN_JOB_END);
            mabUsedBatches[lu16BatchIndex] = true;
        }

        CgsSystem::JobManager()->AddTree(*lpNULLJob);
        return lpNULLJob;
    }

}
}

#undef CGS_ARTIST_LINESTREAM_FILE
