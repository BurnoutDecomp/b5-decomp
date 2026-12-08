#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator.h"

#include <new>     // placement new (per-batch job construction in Prepare)

#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"              // CgsDev::StrStream (the streamed asserts)
#include "rw/core/stdc/util.h"                                            // rw::core::stdc::Min (the Run*Stream job count)
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // CgsDev::PerfMonCpu::AddMonitor
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h" // CollisionResultList (complete: by-value return)
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsPrimitivePairList.h" // PrimitivePairList::GetNumTests
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsTriangleList.h"      // TriangleList (descriptor copy)
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsPrimitiveListWithTriangleListJobDesc.h" // the type-11 descriptor
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsPrimitiveListWithTriangleListStreamJobDesc.h" // the type-12 descriptor + its StreamCommand
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsPrimitivePairListJobDesc.h" // the type-10 descriptor (CollidePrimitivePairList)
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsSweptSphereListWithTriangleListJobDesc.h" // the type-13 descriptor (CollideSweptSphereListWithTriangleList)
#include "GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamProducer.h"        // SimpleDataStreamProducer (CreateFillTriangleCacheStream)
#include "GameShared/GameClasses/System/CgsHardwareInit.h"
#include "SDKs/EATech/eajobs/job.h"                                                       // EA::Jobs::Job (AllocateJob)
#include "SDKs/EATech/eajobs/job_scheduler.h"

// includes folded in from the CgsCollisionGenerator_w*.cpp partfiles (2026-09-15)
#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h"            // AxisAlignedBox
#include "GameShared/GameClasses/Geometric/Primitives/CgsLine.h"                      // CgsGeometric::Line
#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoupListSpatialMap.h" // PolygonSoupListSpatialMap
#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoupSpacialNode.h" // PolygonSoupLeafNode
#include "GameShared/GameClasses/Geometric/Intersection/CgsPolygonSoupTests.h"       // IntersectLinePolygonSoup{Nearest,}SingleSided
#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"              // TestLineStartEndAxisAlignedBox (the long arm's per-leaf slab test)
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"                    // CgsGeometric::Sphere (TestSphereAgainstPolySoupList)
#include "rw/math/vpu/vector4_operation.h"                                            // vpu::operator+ / operator- (the sphere's box)
#include "rw/math/vpu/vector3_operation.h"                                            // vpu::MagnitudeSquared / Min / Max on the line's Vector3 endpoints
#include <cstring>   // std::memcpy (the 14-qword result copy)
#include <vectorintrinsics.h> // native line-box vminfp / vmaxfp
#define CGS_ARTIST_CGSCOLLISIONGENERATOR_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\collision\\ContactGenerator/CgsCollisionGenerator.cpp"
// The header's own spelling: GetResultList's assert is a header line in DWARF (CgsCollisionGenerator.h:303) and ARTIST's
// standalone copy 0x825B2AE0 loads this path (0x8208FD88) with line 0x12F.
#define CGS_ARTIST_CGSCOLLISIONGENERATOR_HEADER "..\\..\\..\\GameShared\\GameClasses\\SceneManager/Collision/ContactGenerator/CgsCollisionGenerator.h"
// GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator.cpp
//
// BaseCollisionGenerator lifecycle + collision-batch ring management. Reconstructed from the
// X360 ARTIST asm (ground truth for offsets/counts) with member names/shape from the DecFIGS
// DWARF. The batch ring is 64 wide on X360 (KU16_MAX_NUM_BATCHES); mabUsedBatches[i] tracks
// which of the 64 embedded jobs is in flight.
//
// The synchronous line drivers (CollideLineAgainstPolySoupList, CollideLineAgainstPolySoupList-
// Nearest, TestLineAgainstPolySoupListDoubleSided) are in the folded scene-query section at the
// end of this file.
//
// The streamed Run*/Add*/Create* family is in CgsCollisionGenerator_CollideStreams.cpp and
// CgsCollisionGenerator_LineStream.cpp; the synchronous primitive legs are below.

namespace CgsSceneManager
{
namespace CgsCollision
{

// Static perfmon latch (X360 byte_83011D70 / dword_82F310B4).
bool BaseCollisionGenerator::_mbInitializedPerfMons = false;
s32  BaseCollisionGenerator::_miStartJobsPerfMon    = 0;

// =================================================================================================
// byte_82F310B0 -- the file-scope "optimised box tests are available" switch that
// CollidePrimitiveListAgainstTriangleList ANDs with its caller's request before seating the
// descriptor flag. AUTHORED NAME (0x82F310B0 carries no symbol and no DWARF candidate is
// identified), MEASURED VALUE.
//
// MEASURED 2026-08-19 with headless IDA 9.3 on a PRIVATE copy of IDA Files/BURNOUT_X360_ARTIST.XEX.i64
// (scratchpad/waveQ6/ida_worldc/): the 64 bytes at 0x82F310A0 read
//     00000000 00000000 00000000 82000B1C  01000000 FFFFFFFF 82000B1C 00000000 ...
// so 0x82F310B0 == 0x01, and an `idautils.XrefsTo` scan over the WHOLE IDB returns EXACTLY ONE
// reference to it -- the `lbz` at 0x828142A8 in that one function. No writer is known to IDA.
// ⚠️ WHY THE 0x82FB9xxx "PLACEHOLDER ZERO" TRAP (gotcha 13) DOES NOT APPLY HERE, stated so nobody
// has to re-derive it: that trap is zero-in-the-static-image + a dynamic-initialiser thunk that
// writes the real value at startup. This byte is NON-ZERO in the static image and sits inside an
// initialised .data run beside a live pointer word (0x82000B1C), so there is nothing for a thunk
// to supply. (I did NOT walk the 0x82CD0014..0x82CD3170 initialiser table for this address -- the
// static value plus the single-xref scan is the whole measurement, and it is stated as such.)
// So the shipped console build has the switch ON. ⚠️ The read is a RUNTIME load, not a folded
// constant, so the AND is reproduced at the use site rather than optimised away here.
// ⚠️ ITS HOME IS NOT RECOVERED. The DWARF names no such variable in CgsCollisionGenerator.cpp, so
// this is a file-local definition in the same MOVE-WHEN-IT-LANDS form the tree already uses for
// KF_TRIANGLE_CACHE_PADDING (PropManager_wQ_03.cpp:60) and for byte_82F2A39C's twin in
// PropManager_wQ2_03.cpp. If a real home appears, collapse it there.
// =================================================================================================
static volatile bool sbOptimisedBoxTestsEnabled = true;

// X360 0x828105F8. Register the shared "StartJobs" CPU perfmon exactly once (guarded by the
// static latch).
void BaseCollisionGenerator::Construct()
{
    if (!_mbInitializedPerfMons)
    {
        _miStartJobsPerfMon = CgsDev::PerfMonCpu::AddMonitor("StartJobs", CgsDev::E_PMP_12, false, 10.0f, true);
        _mbInitializedPerfMons = true;
    }
}

// X360 0x8284CB38. Empty (a single blr; ICF-folded with the generic empty-teardown body many
// other classes share). The console body genuinely does nothing.
void BaseCollisionGenerator::Destruct()
{
}

// X360 0x82810660. Reset the batch/result bookkeeping, adopt the caller's result buffer into
// the bump allocator (16-byte aligned), and construct all 64 collision batches (each batch's
// embedded job in its empty state). The generator lives in raw IOBuffer-stack memory, so the
// sub-object constructors are run here rather than by an aggregate ctor. Always returns true.
bool BaseCollisionGenerator::Prepare(void* lpResultBuffer, s32 liResultBufferSize)
{
    mu16NumUsedResultLists = 0;
    mu16NumUsedBatches     = 0;
    // ARTIST 0x828106A4 clears all 64 batch flags as one span.
    std::memset(mabUsedBatches, 0, sizeof(mabUsedBatches));

    mCollisionResultsAllocator.Construct();
    mCollisionResultsAllocator.Create(lpResultBuffer, static_cast<size_t>(liResultBufferSize));
    mCollisionResultsAllocator.SetAlignment(16);

    for (s32 liBatch = 0; liBatch < KU16_MAX_NUM_BATCHES; ++liBatch)
        new (&maCollisionBatches[liBatch]) CollisionBatch();

    return true;
}

// X360 0x828128D8. Drain the ring: wait on every in-flight batch job, then clear its used flag.
void BaseCollisionGenerator::Finish()
{
    for (u16 lu16BatchIndex = 0; lu16BatchIndex < KU16_MAX_NUM_BATCHES; ++lu16BatchIndex)
    {
        if (mabUsedBatches[lu16BatchIndex])
        {
            maCollisionBatches[lu16BatchIndex].WaitOn();
            mabUsedBatches[lu16BatchIndex] = false;
        }
    }
}

// X360 0x82810718. Wait on one specific batch's job and release its slot. Asserts the slot was
// actually in use first.
void BaseCollisionGenerator::FinishBatch(u16 lu16BatchIndex)
{
    CGS_ASSERT_AT(mabUsedBatches[lu16BatchIndex],
               "Attempting to finsh a batch that hasn't been started", CGS_ARTIST_CGSCOLLISIONGENERATOR_FILE, 184);
    maCollisionBatches[lu16BatchIndex].WaitOn();
    mabUsedBatches[lu16BatchIndex] = false;
}

// X360 0x82810960. Claim the next slot in the 64-wide batch ring: if that slot is still busy,
// finish it first, then bump the running count and mark the slot in use. Returns the slot index.
u16 BaseCollisionGenerator::CreateNewBatch()
{
    const u16 lu16BatchIndex = static_cast<u16>(mu16NumUsedBatches % KU16_MAX_NUM_BATCHES);

    if (mabUsedBatches[lu16BatchIndex])
        FinishBatch(lu16BatchIndex);

    ++mu16NumUsedBatches;

    CGS_ASSERT_AT(!mabUsedBatches[lu16BatchIndex], "Trying to use a job thats already in use", CGS_ARTIST_CGSCOLLISIONGENERATOR_FILE, 324);

    mabUsedBatches[lu16BatchIndex] = true;
    return lu16BatchIndex;
}

// X360 0x825B2AE0. Return a by-value copy of the luIndex'th result list. Bounds-checked
// against mu16NumUsedResultLists first, then the CollisionResultList the slot points to is
// copied into the caller's sret storage (the asm loads the 4-word list header from
// mapCollisionResultLists[luIndex] and stores it into the return buffer). The assert
// message is verbatim X360 rodata (CgsCollisionGenerator.h:303, the header path ARTIST loads).
CollisionResultList BaseCollisionGenerator::GetResultList(u16 luIndex) const
{
    CGS_ASSERT_AT(luIndex < mu16NumUsedResultLists, "luIndex < mu16NumUsedResultLists",
                  CGS_ARTIST_CGSCOLLISIONGENERATOR_HEADER, 303);
    return *mapCollisionResultLists[luIndex];
}

// X360 0x82810588. Allocate sizeof(Job) bytes from the result bump allocator at 128-byte
// alignment, placement-construct one empty (null-named) EA::Jobs::Job in it, then restore the
// allocator's previous alignment. Returns null when the bump allocator overflows (the asm's
// `beq` short-circuits the Job ctor to a null result). The allocator's live alignment is read
// back via GetAlignment() (X360 reads the allocator's alignment member directly, +0x10) so the
// burst is alignment-neutral to the caller.
EA::Jobs::Job* BaseCollisionGenerator::AllocateJob()
{
    const size_t lnSavedAlignment = mCollisionResultsAllocator.GetAlignment();
    CgsMemory::LinearMalloc& lrAllocator = mCollisionResultsAllocator;
    lrAllocator.SetAlignment(128);

    void* lpvJobMemory = lrAllocator.Malloc(sizeof(EA::Jobs::Job));
    EA::Jobs::Job* lpJob = lpvJobMemory ? new (lpvJobMemory) EA::Jobs::Job(0) : 0;

    lrAllocator.SetAlignment(lnSavedAlignment);
    return lpJob;
}

// CreateFillTriangleCacheStream, DWARF CgsCollisionGenerator.cpp:473 (locals liOrigAlignment :476, lpStreamProducer :480,
// liCommandBufferSize / liResultBufferSize :485, lpCommandBuffer :492, lpResultBuffer :493; the two streamed asserts :482 /
// :496 are ARTIST's lines at 0x82810AB4 / 0x82810B58, their messages the image's strings at 0x820DAFCC / 0x820DAFA8).
// 32-byte command records and 16-byte result records (`li r4,0x20` / `li r6,0x10` at 0x82810AC4..0x82810ACC). ARTIST 0x828109F8.
CgsMemory::SimpleDataStreamProducer*
BaseCollisionGenerator::CreateFillTriangleCacheStream(s32 liMaxTriangleCaches)
{
    const s32 liOrigAlignment = mCollisionResultsAllocator.GetAlignment();
    mCollisionResultsAllocator.SetAlignment(128);

    CgsMemory::SimpleDataStreamProducer* lpStreamProducer =
        static_cast<CgsMemory::SimpleDataStreamProducer*>(
            mCollisionResultsAllocator.Malloc(sizeof(CgsMemory::SimpleDataStreamProducer)));
    CGS_ASSERT_STREAM_AT(lpStreamProducer != 0, "Failed to allocate stream producer\n",
                         CGS_ARTIST_CGSCOLLISIONGENERATOR_FILE, 482);

    s32 liCommandBufferSize;
    s32 liResultBufferSize;
    CgsMemory::SimpleDataStreamProducer::GetRequiredBufferSizes(
        liMaxTriangleCaches, 32, liMaxTriangleCaches, 16, &liCommandBufferSize, &liResultBufferSize);

    void* lpCommandBuffer = mCollisionResultsAllocator.Malloc(liCommandBufferSize);
    void* lpResultBuffer = mCollisionResultsAllocator.Malloc(liResultBufferSize);
    CGS_ASSERT_STREAM_AT(lpCommandBuffer != 0 && lpResultBuffer != 0, "Failed to allocate stream buffers\n",
                         CGS_ARTIST_CGSCOLLISIONGENERATOR_FILE, 496);

    lpStreamProducer->Construct(liMaxTriangleCaches, 32, lpCommandBuffer, liMaxTriangleCaches, 16, lpResultBuffer);

    mCollisionResultsAllocator.SetAlignment(liOrigAlignment);
    return lpStreamProducer;
}

// ARTIST 0x82814080.
u16 BaseCollisionGenerator::CollideSweptSphereListWithTriangleList(
    const SweptSphereList* lpSweptSphereList, const TriangleList* lpTriangleList,
    u16 lu16MaxNumCollisions, f32 lfPadding, u32 luUserTagA, u16 lu16UserTagB)
{
    const u16 lu16ResultListIndex = PrepareNewPrimitiveTestResultsList(lu16MaxNumCollisions, luUserTagA, lu16UserTagB);
    const u16 lu16BatchIndex = CreateNewBatch();
    static_cast<SweptSphereListWithTriangleListJobDesc*>(maCollisionBatches[lu16BatchIndex].GetJobDescription().GetBuffer())->Prepare(
        lpSweptSphereList, lpTriangleList, mapCollisionResultLists[lu16ResultListIndex], lfPadding);

    CgsDev::PerfMonCpu::StartMonitor(_miStartJobsPerfMon);
    maCollisionBatches[lu16BatchIndex].StartJob();
    CgsDev::PerfMonCpu::StopMonitor(_miStartJobsPerfMon);
    return lu16ResultListIndex;
}

// ARTIST 0x82814138.
u16 BaseCollisionGenerator::CollidePrimitivePairList(
    const PrimitivePairList* lpPrimitiveList, u16 lu16MaxNumCollisions,
    u32 luUserTagA, u16 lu16UserTagB)
{
    const u16 lu16ResultListIndex = PrepareNewPrimitiveTestResultsList(lu16MaxNumCollisions, luUserTagA, lu16UserTagB);
    const u16 lu16BatchIndex = CreateNewBatch();
    static_cast<PrimitivePairListJobDesc*>(maCollisionBatches[lu16BatchIndex].GetJobDescription().GetBuffer())->Prepare(
        lpPrimitiveList, mapCollisionResultLists[lu16ResultListIndex]);

    CgsDev::PerfMonCpu::StartMonitor(_miStartJobsPerfMon);
    maCollisionBatches[lu16BatchIndex].StartJob();
    CgsDev::PerfMonCpu::StopMonitor(_miStartJobsPerfMon);
    return lu16ResultListIndex;
}

// ARTIST 0x828141D8.
u16 BaseCollisionGenerator::CollidePrimitiveListAgainstTriangleList(
    const PrimitivePairList* lpPrimitiveList, const TriangleList* lpTriangleList,
    u16 lu16MaxResults, u32 luUserTagA, u16 lu16UserTagB, bool lbUseOptimisedBoxTests)
{
    CGS_ASSERT_AT(lpPrimitiveList != 0, "lpPrimitiveList != NULL", CGS_ARTIST_CGSCOLLISIONGENERATOR_FILE, 1940);        // 0x82814218
    CGS_ASSERT_AT(lpTriangleList != 0, "lpTriangleList != NULL", CGS_ARTIST_CGSCOLLISIONGENERATOR_FILE, 1941);          // 0x8281423C
    CGS_ASSERT_AT(lpPrimitiveList->GetNumTests() > 0, "lpPrimitiveList->GetNumTests() > 0",
                  CGS_ARTIST_CGSCOLLISIONGENERATOR_FILE, 1942);                                                          // 0x82814264

    const u16 lu16ResultListIndex = PrepareNewPrimitiveTestResultsList(lu16MaxResults, luUserTagA, lu16UserTagB);
    const u16 lu16BatchIndex = CreateNewBatch();
    static_cast<PrimitiveListWithTriangleListJobDesc*>(maCollisionBatches[lu16BatchIndex].GetJobDescription().GetBuffer())->Prepare(
        lpPrimitiveList, lpTriangleList, mapCollisionResultLists[lu16ResultListIndex],
        sbOptimisedBoxTestsEnabled && lbUseOptimisedBoxTests);

    CgsDev::PerfMonCpu::StartMonitor(_miStartJobsPerfMon);
    maCollisionBatches[lu16BatchIndex].StartJob();
    CgsDev::PerfMonCpu::StopMonitor(_miStartJobsPerfMon);
    return lu16ResultListIndex;
}

// =================================================================================================
// ⭐⭐⭐ THE PRIMITIVE-PAIR-LIST vs TRIANGLE-LIST STREAM FAMILY -- LANDED 2026-08-19 (wave Q6,
// cluster pstream). Three functions, and this is the arm the console's runtime selector actually
// takes for prop/part-vs-world collision, so it is the LIVE half of "a smashed prop's parts land
// on the road instead of falling through it".
//
//   AddPrimitiveListWithTriangleListToStream         @0x82811D40  (35)   the command POSTER
//   CreateCollidePrimitiveListWithTriangleListStream @0x82811DD0  (98)   the producer FACTORY
//   RunCollidePrimitiveListWithTriangleListStream    @0x82811F58  (80)   the batch DISPATCHER
//
// WHY THEY LIVE IN THIS TU. The DWARF puts all three in CgsCollisionGenerator.cpp (source lines
// 1996 / 2028 / 2076 -- the same dumpfile that names their parameters and locals), which is this
// file. The tree's sibling partfile CgsCollisionGenerator_CollideStreams.cpp holds the three
// OTHER collide-stream families; it is not this owner's file, and its Create* helper has
// internal linkage, which is why the factory below is open-coded rather than calling it. See the
// factory's own banner.
//
// CONSUMERS (xrefs measured this wave with headless IDA 9.3 on a private .i64 copy):
//   Add  @0x82811D40 -- DeformableObject::DoBodyPartWorldContactGeneration x2 (0x82609720 /
//                       0x82609840), ::DoDetachedWheelWorldContactGeneration (0x82609AA4),
//                       PropManager::DoPartWorldContactGeneration (0x826120C0) and
//                       ::DoPropInstanceWorldContactGeneration (0x8261261C). The last two are
//                       LANDED AND MOUNTED (PropManager_wQ2_03.cpp), which is why this body had
//                       to exist this wave and not later: "LNK2019 resolves before /OPT:REF
//                       discards" (build_game_exe.bat:544).
//   Create/Run       -- PropManager::BeginPropWorldContactGeneration @0x82628CB0 (the Create at
//                       0x82628D00 with `li r4, 0x64` == 100 max commands, the Run at
//                       0x82628E00) and VehicleManager::StartPartContactGeneration @0x8262C344 /
//                       @0x8262C3DC.
//
// ⚠️ THE TYPE-12 WORKER IS REAL AS OF THIS WAVE (ContactGeneratorJob::
// ExecutePrimitiveListWithTriangleListStream @0x82926650, ContactGeneratorJob.cpp), so a command
// posted here is drained. ⭐ AND WHAT IT DRAINS INTO IS REAL TOO -- the 849-instruction non-stream
// kernel ExecutePrimitiveListWithTriangleList @0x82925908 has been a full body since wave Q6
// round 3 (2026-08-19), in ContactGeneratorJob.cpp, with ::BuildGPInstance @0x829222A0 and
// ::CollideGPInstances @0x829253C8 landing beside it in ContactGeneratorJob_wQ6_01.cpp. Nothing
// on this leg is gated any more (this paragraph called it a LOUD NAMED GATE for a wave after it
// landed).
// =================================================================================================

// -------------------------------------------------------------------------------------------------
// BaseCollisionGenerator::AddPrimitiveListWithTriangleListToStream @0x82811D40 (35 asm insns)
//
// ⚠️ EXPORT-SET HOLE: there is no .ida-exports/BURNOUT_X360_ARTIST.XEX/0x82811D40.json. All 35
// instructions (raw words included) were read out of a PRIVATE copy of the .i64 with headless
// IDA 9.3 this wave -- scratchpad/waveQ6/ida_pstream/{dump_ps.py,out.json}. Hex-Rays pseudocode
// was not available and was not used.
//
// ---- REGISTER MAP, read off the prologue --------------------------------------------------------
//   r3 this  r4 lpSPrimList  r5 lpTriangleList  r6 lu16MaxNumCollisions  r7 lbUseOptimisedBoxTests
//   r8 luUserTagA  r9 lu16UserTagB  r10 lpPrimitiveTriangleStream
// SEVEN GPR arguments and NO float -- this family carries a bool where the sphere families carry
// lfPadding, so AGENTS.md gotcha 3 (a float arg skipping a GPR slot) does NOT bite here. The
// spills at 0x82811D4C..0x82811D68 are r31=r4, r27=r5, r26=r7, r29=r10, r30=r3, and the
// re-shuffle r4=r6 / r5=r8 / r6=r9 is the argument set for the call on the next line.
//
// ---- DECODE, address by address -----------------------------------------------------------------
//   0x82811D6C  bl PrepareNewPrimitiveTestResultsList(maxCollisions, tagA, tagB) -> r28 = index.
//   0x82811D7C  stb r26, sp+0x68   -> command +0x18   the bool (stored FIRST on the console)
//   0x82811D70/84, 88/8C, 90/94    lwz/stw pairList words 0,4,8 -> command +0x00/+0x04/+0x08
//   0x82811D98/9C  ld/std triangle list (one 8-byte console pair) -> command +0x0C
//   0x82811DA0..0x82811DB0  `clrlwi r11,r28,16 ; addi r11,r11,0x4820 ; slwi r11,r11,2 ;
//               lwzx r11,r11,r30` == this + 0x12080 + index*4 == mapCollisionResultLists[index],
//               stored to command +0x14.
//               ⚠️ 0x12080 IS A CONSOLE OFFSET (gotcha 1) -- the host array holds 8-byte pointers
//               behind a wider IOBuffer base. Reached BY NAME below.
//   0x82811D80/0x82811DB4  `addi r3, r29, 0x80 ; bl DataStreamCommandPoster::AddCommand` --
//               producer+0x80 is SimpleDataStreamProducer::mCommandPoster.
//   0x82811DC0  stw r3, 0x104(r29) -> the producer's miNumAddedCommands.
//               Those two together are exactly the committed
//               SimpleDataStreamProducer::AddCommand (CgsSimpleDataStreamProducer.cpp:121,
//               `miNumAddedCommands = mCommandPoster.AddCommand(lpCommand);`), so the pair is
//               written as that one call -- the same reduction the two committed Add* siblings
//               in CgsCollisionGenerator_CollideStreams.cpp already make.
//   0x82811DBC  `mr r3, r28` -- the result-list index, NOT truncated on the return path, which is
//               why this tree types the two Add* siblings (and this one) s32 while the DWARF
//               spells them uint16_t. Every measured call site drops the value.
// -------------------------------------------------------------------------------------------------
u16 BaseCollisionGenerator::AddPrimitiveListWithTriangleListToStream(
    const PrimitivePairList*             lpSPrimList,
    const TriangleList*                  lpTriangleList,
    u16                                  lu16MaxNumCollisions,
    bool                                 lbUseOptimisedBoxTests,
    u32                                  luUserTagA,
    u16                                  lu16UserTagB,
    CgsMemory::SimpleDataStreamProducer* lpPrimitiveTriangleStream)
{
    const u16 lu16ResultListIndex =
        PrepareNewPrimitiveTestResultsList(lu16MaxNumCollisions, luUserTagA, lu16UserTagB); // 0x82811D6C

    PrimitiveListWithTriangleListStreamJobDesc::StreamCommand lCommand;
    lCommand.mbUseOptimisedBoxTests = lbUseOptimisedBoxTests;                  // 0x82811D7C (+0x18)
    lCommand.mPairList              = *lpSPrimList;                            // +0x00..+0x08
    lCommand.mTriangleList          = *lpTriangleList;                         // +0x0C
    lCommand.mpResultsList =
        mapCollisionResultLists[lu16ResultListIndex];          // +0x14, by NAME

    lpPrimitiveTriangleStream->AddCommand(&lCommand);                          // 0x82811DB4 + 0x82811DC0

    return lu16ResultListIndex;                                                  // 0x82811DBC
}

// CreateCollidePrimitiveListWithTriangleListStream, DWARF CgsCollisionGenerator.cpp:2028 (liOrigAlignment :2031,
// lpStreamProducer :2035, liCommandBufferSize / liResultBufferSize :2040, lpCommandBuffer :2047). ARTIST 0x82811DD0: the
// streamed asserts sit on :2037 / :2049 (li r5,0x7F5 / 0x801 at 0x82811E80 / 0x82811F0C); the stream carries 32-byte commands
// (the 16-aligned StreamCommand's size) and no result lane: `li r5,0 ; li r6,0` into GetRequiredBufferSizes, three zeros into
// Construct (0x82811E9C..0x82811F3C).
CgsMemory::SimpleDataStreamProducer*
BaseCollisionGenerator::CreateCollidePrimitiveListWithTriangleListStream(s32 liMaxTests)
{
    const s32 liOrigAlignment = mCollisionResultsAllocator.GetAlignment();
    mCollisionResultsAllocator.SetAlignment(128);

    CgsMemory::SimpleDataStreamProducer* lpStreamProducer =
        static_cast<CgsMemory::SimpleDataStreamProducer*>(
            mCollisionResultsAllocator.Malloc(sizeof(CgsMemory::SimpleDataStreamProducer)));
    CGS_ASSERT_STREAM_AT(lpStreamProducer != 0, "Failed to allocate stream producer\n",
                         CGS_ARTIST_CGSCOLLISIONGENERATOR_FILE, 2037);

    s32 liCommandBufferSize;
    s32 liResultBufferSize;
    CgsMemory::SimpleDataStreamProducer::GetRequiredBufferSizes(
        liMaxTests, static_cast<s32>(sizeof(PrimitiveListWithTriangleListStreamJobDesc::StreamCommand)), 0, 0, &liCommandBufferSize, &liResultBufferSize);

    void* lpCommandBuffer = mCollisionResultsAllocator.Malloc(liCommandBufferSize);
    CGS_ASSERT_STREAM_AT(lpCommandBuffer != 0, "Failed to allocate stream buffers\n",
                         CGS_ARTIST_CGSCOLLISIONGENERATOR_FILE, 2049);

    lpStreamProducer->Construct(liMaxTests, static_cast<s32>(sizeof(PrimitiveListWithTriangleListStreamJobDesc::StreamCommand)), lpCommandBuffer, 0, 0, 0);

    mCollisionResultsAllocator.SetAlignment(liOrigAlignment);
    return lpStreamProducer;
}

// RunCollidePrimitiveListWithTriangleListStream, DWARF CgsCollisionGenerator.cpp:2076 (liNumJobs :2088, lpNULLJob :2094, liJobIndex :2097,
// lu16BatchIndex :2101); PS3 statements: :2079 empty stream returns, :2088 Min(commands, max jobs), :2094 AllocateJob, :2102 CreateNewBatch,
// :2103 the batch's PreparePrimitiveListWithTriangleListStream, :2105 StartMonitor, :2106 DependsOn(SetupJob()), :2107 StopMonitor, :2110
// AddTree. The X360 cap is 3 jobs (`li r29,3` at 0x82811F90; the PS3 listing compares with 4). ARTIST 0x82811F58.
EA::Jobs::Job* BaseCollisionGenerator::RunCollidePrimitiveListWithTriangleListStream(
    CgsMemory::SimpleDataStreamProducer* lpStream)
{
    if (lpStream->GetNumCommands() == 0)
        return 0;

    const s32 liNumJobs = rw::core::stdc::Min(3, lpStream->GetNumCommands());
    EA::Jobs::Job* lpNULLJob = AllocateJob();
    for (s32 liJobIndex = 0; liJobIndex < liNumJobs; ++liJobIndex)
    {
        const u16 lu16BatchIndex = CreateNewBatch();
        maCollisionBatches[lu16BatchIndex].PreparePrimitiveListWithTriangleListStream(lpStream);

        CgsDev::PerfMonCpu::StartMonitor(_miStartJobsPerfMon);
        lpNULLJob->DependsOn(*maCollisionBatches[lu16BatchIndex].SetupJob(), EA::Jobs::Event::EVENT_WHEN_JOB_END);
        CgsDev::PerfMonCpu::StopMonitor(_miStartJobsPerfMon);
    }

    CgsSystem::JobManager()->AddTree(*lpNULLJob);
    return lpNULLJob;
}

}
}

// ============================================================================
// FOLDED FROM CgsCollisionGenerator_wSQ1.cpp (wave SQ1) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// =================================================================================================
// GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator_wSQ1.cpp
//
// BaseCollisionGenerator::CollideLineAgainstPolySoupListNearest @0x828131C0 (494 insns) --
// THE RAY-vs-STATIC-WORLD KERNEL DRIVER of the scene-query pipeline. Scene-query wave 1 landed it
// as a loud trap (2026-09-02, morning); wave 1b (same day) bodies the short-line arm on top of
// PolygonSoupListSpatialMap::RunQuery @0x82843A80 and CgsGeometric::
// IntersectLinePolygonSoupNearestSingleSided @0x8283BC98, both reconstructed in the same commit.
//
// Reachability: SceneManagerModule::ProcessTriangleCollisionLineTestNearests (direct arm) and
// ProcessLineTestNearest (the world-race arm) -- every race car's above-ground ray, every frame.
//
// ---- DECODE, address by address ----------------------------------------------------------------
//   0x828131E4..0x82813244  CGS_ASSERT(Line::IsValid(line), "Invalid line") -- :1023
//   0x8281324C  bl PrepareNewPrimitiveTestResultsList(1, tagA, tagB) -> r3 = the index (returned)
//   0x82813254  lvx128 v127 <- line+0x00 (start, all four lanes); v123 <- line+0x10 (end)
//   0x82813260  vsubfp128 v126 = end - start
//   0x82813268  `vspltisw v0, 2 ; vcfsx v0, v0, 0` = {2,2,2,2}
//   0x82813278  r16 = 4*(idx + 0x4820) -> mapCollisionResultLists[idx] (0x12080 == the console
//               offsetof; reached BY NAME here) ; r15 = list->mpResults ; r14 = r15 + 0x50
//   0x82813290  stvx128 v0 -> [r14]  : the single CollisionResult's +0x50 lane seeded to 2.0
//   0x82813298  vmsum3fp128 v12 = |end-start|^2 (xyz) ; vcmpgtfp. 400.0 > v12
//   -- short arm (under 20 m) --
//   0x828132B4  vmaxfp/vminfp of start,end -> AxisAlignedBox {min,max} on the stack
//   0x828132C8  bl PolygonSoupListSpatialMap::RunQuery(map, &box) -> r3 = leaf count
//   loop        idx = map->mpOutputQueryBuffer[i] (+0x58) ; leaf = map->mpLeafNodes (+0x48) +
//               48*idx ; six vcmpgefp lanes (leaf.max >= box.min, box.max >= leaf.min), xyz
//               reduced by vpermwi 0x4B/0x87 ; skip on no overlap ;
//               bl IntersectLinePolygonSoupNearestSingleSided(leaf.mpPolygonSoup (+0x20), tmp)
//               with v1 = start, v2 = end ; `vcmpeqfp128. v0, v1, zero` -> skip on no hit ;
//               `vcmpgtfp. best+0x50, tmp+0x50` -> copy 14 qwords tmp -> best when strictly nearer
//   -- long arm (20 m and over) -- (crash parity FX-GEOMETRIC, 2026-09-24; a named trap before)
//   0x82813440  n = sub_82843E98(map, &line) == PolygonSoupListSpatialMap::RunQuery(const Line&),
//               the segment's leaf gather ; n <= 0 -> the count store (0x82813918)
//   per leaf (0x8281348C, count-down r17, byte cursor r19 over mpOutputQueryBuffer (+0x58)):
//     leaf (r26) = mpLeafNodes (+0x48) + 48 * mpOutputQueryBuffer[i]
//     0x8281348C..0x82813870  CgsGeometric::TestLineStartEndAxisAlignedBox(start, end, leaf box)
//                 INLINED WHOLE, as in the all-hits twin: vrefp128 + three Newton-Raphson steps
//                 (0x828134D8..0x8281350C), the "Line reciprocal X / Y / Z is 0\n" tripwires
//                 (0x1B9 / 0x1BA / 0x1BB == CgsLineTests.cpp:441..443, strings 0x820DB18C /
//                 0x820DB174 / 0x820DB15C), the endpoint-inside and six face terms
//     0x82813874  `vcmpeqfp128. mask, 0` -> no hit -> next leaf
//     0x8281389C  IntersectLinePolygonSoupNearestSingleSided(*leaf.mpPolygonSoup (+0x20), &tmp
//                 (sp+0x120), v1 = start, v2 = end) ; `vcmpeqfp128. v1, 0` -> no hit -> next leaf
//     0x828138C4  `vcmpgtfp. best+0x50, tmp+0x50` -> copy 14 qwords tmp -> best when strictly
//                 nearer -- the short arm's leaf body exactly
//   0x8281390C  reload this / the list offset / idx from the stack and join the count store
//   0x82813930  `vcfsx 1.0 ; vcmpgefp. 1.0 >= best+0x50` ; `sth -> list+0x0C` (mu16NumResults)
//               = 1 on a hit, 0 otherwise. This is the ONLY write of the count on this leg.
//   return      the result-list index.
//
// ⚠️ CONSOLE QUIRK, REPRODUCED, NOT FIXED: PrepareNewPrimitiveTestResultsList(1, ...) allocates
// KI_PRIMITIVE_TEST_RESULT_MEMORY_SIZE * 1 == 80 bytes for the result, but the record this leg
// keeps in it is 112 bytes (+0x50 t lane, +0x60 tag lane -- exactly the bytes past the block). The
// console writes them into the linear allocator's not-yet-claimed tail; both consumers read the
// record BEFORE the next Prepare* claims anything, so it works by ordering. Same here (the
// allocator is CgsMemory::LinearMalloc, a bump allocator with slack). Widening the allocation
// would be an invented arm and would move every later block.
// =================================================================================================

namespace CgsSceneManager
{
namespace CgsCollision
{
    namespace
    {
        // The six-lane box overlap the loop does inline (leaf.max >= box.min && box.max >= leaf.min,
        // xyz only -- `vpermwi128 0x4B / 0x87 ; vspltw 0` drop the w lane).
        inline bool LeafOverlapsBoxXYZ(const CgsGeometric::AxisAlignedBox& lrLeaf,
                                       const CgsGeometric::AxisAlignedBox& lrBox)
        {
            if (!(lrLeaf.mMax.GetX().GetFloat() >= lrBox.mMin.GetX().GetFloat())) return false;
            if (!(lrLeaf.mMax.GetY().GetFloat() >= lrBox.mMin.GetY().GetFloat())) return false;
            if (!(lrLeaf.mMax.GetZ().GetFloat() >= lrBox.mMin.GetZ().GetFloat())) return false;
            if (!(lrBox.mMax.GetX().GetFloat() >= lrLeaf.mMin.GetX().GetFloat())) return false;
            if (!(lrBox.mMax.GetY().GetFloat() >= lrLeaf.mMin.GetY().GetFloat())) return false;
            if (!(lrBox.mMax.GetZ().GetFloat() >= lrLeaf.mMin.GetZ().GetFloat())) return false;
            return true;
        }

    }

    // CollideLineAgainstPolySoupListNearest @ 0x828131C0 -- the nearest line-vs-static-world test. DWARF CgsCollisionGenerator.cpp:1021..:1190
    // takes `const Line * lpLine` and `const PolygonSoupListSpatialMap * lpSpatialData` and lists the locals lu16ResultListIndex :1044,
    // lLineStart :1069, lLineEnd :1070, liSoup :1071, lpResults :1077, lTempResult :1081, the short arm's lLineBoundingBox :1091 / liNumSoups :1096 /
    // lpSpacialNode :1102 / lpPolySoup :1110 and the long arm's liNumSoups :1128 / lpSpacialNode :1134 / lpPolySoup :1142 (liNodesTested :1072 and
    // liNodesPassed :1073 are counters nothing reads). ARTIST: the assert is the streamed :1023 (0x828131E4..0x82813244); the record's line parameter
    // is seeded with {2,2,2,2} (0x82813268 `vspltisw 2 ; vcfsx`, stored at +0x50 of the list's results memory, 0x82813290); the 20 m split is
    // `MagnitudeSquared(end - start) < 400.0f` (0x82813298); a strictly nearer kernel answer (`vcmpgtfp. best, tmp`, 0x828133E8) replaces the record
    // (the PS3 calls memcpy on the 112-byte struct, :1149 / :1119); the count is `1.0 >= best t` stored through the list's slot (0x82813930).
    // RunQuery is a non-const member (DWARF CgsPolygonSoupListSpatialMap.h:121) of the const map this signature passes (DWARF), so the calls go
    // through a const_cast.
    u16 BaseCollisionGenerator::CollideLineAgainstPolySoupListNearest(
        const CgsGeometric::Line*                      lpLine,
        const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialData,
        u32                                            luUserTagA,
        u16                                            lu16UserTagB)
    {
        CGS_ASSERT_STREAM_AT(lpLine->IsValid(), "Invalid line\n", CGS_ARTIST_CGSCOLLISIONGENERATOR_FILE, 1023);   // :1023

        const u16 lu16ResultListIndex = PrepareNewPrimitiveTestResultsList(1, luUserTagA, lu16UserTagB);   // :1044

        const Vector3 lLineStart = lpLine->GetStart();   // :1069
        const Vector3 lLineEnd = lpLine->GetEnd();       // :1070
        s32 liSoup;                                      // :1071

        CgsGeometric::IntersectLinePolygonSoupResult* lpResults = static_cast<CgsGeometric::IntersectLinePolygonSoupResult*>(
            mapCollisionResultLists[lu16ResultListIndex]->GetResultsMemory());   // :1077
        lpResults->mParam = rw::math::vpu::GetVecFloat_Two();

        CgsGeometric::IntersectLinePolygonSoupResult lTempResult;   // :1081

        // 0x8200889C: the 400.0f literal of the 20 m split.
        if (rw::math::vpu::MagnitudeSquared(lLineEnd - lLineStart) < 400.0f)
        {
            CgsGeometric::AxisAlignedBox lLineBoundingBox;   // :1091
            lLineBoundingBox.SetMin(rw::math::vpu::Min(lLineStart, lLineEnd));
            lLineBoundingBox.SetMax(rw::math::vpu::Max(lLineStart, lLineEnd));

            // const_cast: DWARF passes the map const (lpSpatialData) and declares RunQuery non-const (CgsPolygonSoupListSpatialMap.h:121 / :125).
            const s32 liNumSoups = const_cast<CgsGeometric::PolygonSoupListSpatialMap*>(lpSpatialData)->RunQuery(lLineBoundingBox);   // :1096

            for (liSoup = 0; liSoup < liNumSoups; ++liSoup)
            {
                const CgsGeometric::PolygonSoupLeafNode* lpSpacialNode = lpSpatialData->GetPolygonSoupNodeForResult(liSoup);   // :1102

                if (CgsGeometric::TestAxisAlignedBoxAxisAlignedBox(lLineBoundingBox, lpSpacialNode->mBox).GetBool())
                {
                    const CgsGeometric::PolygonSoup* lpPolySoup = lpSpacialNode->mpPolygonSoup;   // :1110

                    if (CgsGeometric::IntersectLinePolygonSoupNearestSingleSided(*lpPolySoup, &lTempResult, lLineStart, lLineEnd))
                    {
                        if (lTempResult.mParam < lpResults->mParam)
                        {
                            *lpResults = lTempResult;
                        }
                    }
                }
            }
        }
        else
        {
            // const_cast: DWARF passes the map const (lpSpatialData) and declares RunQuery non-const (CgsPolygonSoupListSpatialMap.h:121 / :125).
            const s32 liNumSoups = const_cast<CgsGeometric::PolygonSoupListSpatialMap*>(lpSpatialData)->RunQuery(*lpLine);   // :1128

            for (liSoup = 0; liSoup < liNumSoups; ++liSoup)
            {
                const CgsGeometric::PolygonSoupLeafNode* lpSpacialNode = lpSpatialData->GetPolygonSoupNodeForResult(liSoup);   // :1134

                if (CgsGeometric::TestLineStartEndAxisAlignedBox(lpSpacialNode->mBox, lLineStart, lLineEnd).GetBool())
                {
                    const CgsGeometric::PolygonSoup* lpPolySoup = lpSpacialNode->mpPolygonSoup;   // :1142

                    if (CgsGeometric::IntersectLinePolygonSoupNearestSingleSided(*lpPolySoup, &lTempResult, lLineStart, lLineEnd))
                    {
                        if (lTempResult.mParam < lpResults->mParam)
                        {
                            *lpResults = lTempResult;
                        }
                    }
                }
            }
        }

        mapCollisionResultLists[lu16ResultListIndex]->SetNumResults(lpResults->mParam <= rw::math::vpu::GetVecFloat_One());
        return lu16ResultListIndex;
    }

    // TestLineAgainstPolySoupListDoubleSided @ 0x82813978 -- the YES/NO twin of the nearest test. DWARF CgsCollisionGenerator.cpp:1191..:1270
    // takes `const Line * lpLine` and `const PolygonSoupListSpatialMap * lpSpatialData` and lists the locals lu16ResultListIndex :1195,
    // lLineStart :1205, lLineEnd :1206, liSoup :1207, lpResults :1210, the short arm's lLineBoundingBox :1221 / liNumSoups :1226 / the leaf
    // pointer lpSpatialNode :1232 / lpPolySoup :1238 and the long arm's liNumSoups :1252 / lpSpacialNode :1258 / lpPolySoup :1264. ARTIST
    // seeds the record's line parameter with {2,2,2,2} (`stvx128 v0,r11,r9` 0x82813AAC, r9 = 0x50), splits at 400.0 on |end - start|^2
    // (0x82813A68 loads 0x8200889C; `vmsum3fp128` 0x82813AB0; `vcmpgtfp.` 0x82813AB4), and a hit stores 1 to the list's count and returns
    // (0x82813BC8), no hit stores 0 (0x82813BAC); the count store reloads the list through its slot each time (`lwzx r11,r27,r20`).
    // The assert is the streamed :1193 (`li r5,0x4a9` 0x82813A20). RunQuery is a non-const member (DWARF CgsPolygonSoupListSpatialMap.h:121)
    // of the const map this signature passes (DWARF), so the call goes through a const_cast.
    u16 BaseCollisionGenerator::TestLineAgainstPolySoupListDoubleSided(
        const CgsGeometric::Line*                      lpLine,
        const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialData,
        u32                                            luUserTagA,
        u16                                            lu16UserTagB)
    {
        CGS_ASSERT_STREAM_AT(lpLine->IsValid(), "Invalid line\n", CGS_ARTIST_CGSCOLLISIONGENERATOR_FILE, 1193);   // :1193

        const u16 lu16ResultListIndex = PrepareNewPrimitiveTestResultsList(1, luUserTagA, lu16UserTagB);   // :1195

        const Vector3 lLineStart = lpLine->GetStart();   // :1205
        const Vector3 lLineEnd = lpLine->GetEnd();       // :1206
        s32 liSoup;                                      // :1207

        CgsGeometric::IntersectLinePolygonSoupResult* lpResults = static_cast<CgsGeometric::IntersectLinePolygonSoupResult*>(
            mapCollisionResultLists[lu16ResultListIndex]->GetResultsMemory());   // :1210
        lpResults->mParam = rw::math::vpu::GetVecFloat_Two();

        // 0x8200889C: the 400.0f literal of the 20 m split (all three generators load it).
        if (rw::math::vpu::MagnitudeSquared(lLineEnd - lLineStart) < 400.0f)
        {
            CgsGeometric::AxisAlignedBox lLineBoundingBox;   // :1221
            lLineBoundingBox.SetMin(rw::math::vpu::Min(lLineStart, lLineEnd));
            lLineBoundingBox.SetMax(rw::math::vpu::Max(lLineStart, lLineEnd));

            // const_cast: DWARF passes the map const (lpSpatialData) and declares RunQuery non-const (CgsPolygonSoupListSpatialMap.h:121 / :125).
            const s32 liNumSoups = const_cast<CgsGeometric::PolygonSoupListSpatialMap*>(lpSpatialData)->RunQuery(lLineBoundingBox);   // :1226

            for (liSoup = 0; liSoup < liNumSoups; ++liSoup)
            {
                const CgsGeometric::PolygonSoupLeafNode* lpSpatialNode = lpSpatialData->GetPolygonSoupNodeForResult(liSoup);   // :1232

                if (CgsGeometric::TestAxisAlignedBoxAxisAlignedBox(lLineBoundingBox, lpSpatialNode->mBox).GetBool())
                {
                    const CgsGeometric::PolygonSoup* lpPolySoup = lpSpatialNode->mpPolygonSoup;   // :1238

                    if (CgsGeometric::TestLinePolygonSoupDoubleSided(*lpPolySoup, lLineStart, lLineEnd).GetBool())
                    {
                        mapCollisionResultLists[lu16ResultListIndex]->SetNumResults(1);
                        return lu16ResultListIndex;
                    }
                }
            }
        }
        else
        {
            // const_cast: DWARF passes the map const (lpSpatialData) and declares RunQuery non-const (CgsPolygonSoupListSpatialMap.h:121 / :125).
            const s32 liNumSoups = const_cast<CgsGeometric::PolygonSoupListSpatialMap*>(lpSpatialData)->RunQuery(*lpLine);   // :1252

            for (liSoup = 0; liSoup < liNumSoups; ++liSoup)
            {
                const CgsGeometric::PolygonSoupLeafNode* lpSpacialNode = lpSpatialData->GetPolygonSoupNodeForResult(liSoup);   // :1258

                if (CgsGeometric::TestLineStartEndAxisAlignedBox(lpSpacialNode->mBox, lLineStart, lLineEnd).GetBool())
                {
                    const CgsGeometric::PolygonSoup* lpPolySoup = lpSpacialNode->mpPolygonSoup;   // :1264

                    if (CgsGeometric::TestLinePolygonSoupDoubleSided(*lpPolySoup, lLineStart, lLineEnd).GetBool())
                    {
                        mapCollisionResultLists[lu16ResultListIndex]->SetNumResults(1);
                        return lu16ResultListIndex;
                    }
                }
            }
        }

        mapCollisionResultLists[lu16ResultListIndex]->SetNumResults(0);
        return lu16ResultListIndex;
    }

    // CollideLineAgainstPolySoupList @ 0x82812AE0 -- the all-hits line-vs-static-world test. DWARF CgsCollisionGenerator.cpp:878..:1020 takes
    // `const Line * lpLine`, `const PolygonSoupListSpatialMap * lpSpatialData`, `uint16_t lu16MaxResults`, `uint32_t luUserTagA`, `uint16_t
    // lu16UserTagB` and lists lu16ResultListIndex :901, lLineStart :926, lLineEnd :927, liTotal :928, the short arm's lLineBoundingBox :938 /
    // lpResults :943 / liResultsBufferSize :944 / liSoup :948 / liNumSoups :951 / lpSpacialNode :957 / lpPolySoup :963 and the long arm's lpResults
    // :971 / liResultsBufferSize :972 / liSoup :976 / liNumSoups :979 / lpSpacialNode :985 / lpPolySoup :991. ARTIST: the streamed assert :880
    // (`li r5,0x370` 0x82812B88); the 20 m split `MagnitudeSquared(end - start) < 400.0f` (0x82812BD4 / 0x82812BF8 / 0x82812BFC); the box (0x82812C20
    // vmaxfp128, 0x82812C2C vminfp128); the soup kernel gets `lpResults + liTotal` and `liResultsBufferSize - liTotal` (0x82812CD4..0x82812CE8,
    // 0x82813164..0x82813178), the count store reloads the list through its slot (0x8281319C). RunQuery is a non-const member (DWARF
    // CgsPolygonSoupListSpatialMap.h:121) of the const map this signature passes (DWARF), so the calls go through a const_cast. Both callers pass
    // lu16MaxResults == 0x20 and tags 0 / 0.
    u16 BaseCollisionGenerator::CollideLineAgainstPolySoupList(
        const CgsGeometric::Line*                      lpLine,
        const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialData,
        u16                                            lu16MaxResults,
        u32                                            luUserTagA,
        u16                                            lu16UserTagB)
    {
        CGS_ASSERT_STREAM_AT(lpLine->IsValid(), "Invalid line\n", CGS_ARTIST_CGSCOLLISIONGENERATOR_FILE, 880);   // :880

        const u16 lu16ResultListIndex = PrepareNewPrimitiveTestResultsList(lu16MaxResults, luUserTagA, lu16UserTagB);   // :901

        const Vector3 lLineStart = lpLine->GetStart();   // :926
        const Vector3 lLineEnd = lpLine->GetEnd();       // :927
        s32 liTotal = 0;                                 // :928

        // 0x8200889C: the 400.0f literal of the 20 m split.
        if (rw::math::vpu::MagnitudeSquared(lLineEnd - lLineStart) < 400.0f)
        {
            CgsGeometric::AxisAlignedBox lLineBoundingBox;   // :938
            lLineBoundingBox.SetMin(rw::math::vpu::Min(lLineStart, lLineEnd));
            lLineBoundingBox.SetMax(rw::math::vpu::Max(lLineStart, lLineEnd));

            CgsGeometric::IntersectLinePolygonSoupResult* lpResults = static_cast<CgsGeometric::IntersectLinePolygonSoupResult*>(
                mapCollisionResultLists[lu16ResultListIndex]->GetResultsMemory());   // :943
            const s32 liResultsBufferSize = lu16MaxResults;                          // :944
            s32 liSoup;                                                              // :948

            // const_cast: DWARF passes the map const (lpSpatialData) and declares RunQuery non-const (CgsPolygonSoupListSpatialMap.h:121 / :125).
            const s32 liNumSoups = const_cast<CgsGeometric::PolygonSoupListSpatialMap*>(lpSpatialData)->RunQuery(lLineBoundingBox);   // :951

            for (liSoup = 0; liSoup < liNumSoups; ++liSoup)
            {
                const CgsGeometric::PolygonSoupLeafNode* lpSpacialNode = lpSpatialData->GetPolygonSoupNodeForResult(liSoup);   // :957

                if (CgsGeometric::TestAxisAlignedBoxAxisAlignedBox(lLineBoundingBox, lpSpacialNode->mBox).GetBool())
                {
                    const CgsGeometric::PolygonSoup* lpPolySoup = lpSpacialNode->mpPolygonSoup;   // :963

                    liTotal += CgsGeometric::IntersectLinePolygonSoupSingleSided(
                        *lpPolySoup, lLineStart, lLineEnd, lpResults + liTotal, liResultsBufferSize - liTotal);
                }
            }
        }
        else
        {
            CgsGeometric::IntersectLinePolygonSoupResult* lpResults = static_cast<CgsGeometric::IntersectLinePolygonSoupResult*>(
                mapCollisionResultLists[lu16ResultListIndex]->GetResultsMemory());   // :971
            const s32 liResultsBufferSize = lu16MaxResults;                          // :972
            s32 liSoup;                                                              // :976

            // const_cast: DWARF passes the map const (lpSpatialData) and declares RunQuery non-const (CgsPolygonSoupListSpatialMap.h:121 / :125).
            const s32 liNumSoups = const_cast<CgsGeometric::PolygonSoupListSpatialMap*>(lpSpatialData)->RunQuery(*lpLine);   // :979

            for (liSoup = 0; liSoup < liNumSoups; ++liSoup)
            {
                const CgsGeometric::PolygonSoupLeafNode* lpSpacialNode = lpSpatialData->GetPolygonSoupNodeForResult(liSoup);   // :985

                if (CgsGeometric::TestLineStartEndAxisAlignedBox(lpSpacialNode->mBox, lLineStart, lLineEnd).GetBool())
                {
                    const CgsGeometric::PolygonSoup* lpPolySoup = lpSpacialNode->mpPolygonSoup;   // :991

                    liTotal += CgsGeometric::IntersectLinePolygonSoupSingleSided(
                        *lpPolySoup, lLineStart, lLineEnd, lpResults + liTotal, liResultsBufferSize - liTotal);
                }
            }
        }

        mapCollisionResultLists[lu16ResultListIndex]->SetNumResults(liTotal);   // :1003
        return lu16ResultListIndex;
    }

    // =============================================================================================
    // BaseCollisionGenerator::TestSphereAgainstPolySoupList @ 0x82812950 (~100) -- ADDED 2026-09-25
    // (crash parity FX-FOLLOWUPS item 2). An export HOLE, read with tools/re/ppcdis.py (and the
    // classic-VX / vpermwi128 words decoded by hand). DWARF CgsCollisionGenerator.cpp:814 names the
    // locals lu16ResultListIndex (:817), lSphere (:822), lSphereBoundingBox (:823), liSoup (:834),
    // liNumSoups (:837) and lpSpacialNode (:843), and the calls: vpu::operator+, Sphere::GetRadius,
    // vpu::operator-, CollisionResultList::SetNumResults, GetPolygonSoupNodeForResult, three
    // VecAnd, VecSplat_Word<0>, MaskScalar::GetBool (x2), SetNumResults.
    //
    //   r3 = this, r4 = lpSphere, r5 = lpSpatialData, r6 = tagA, r7 = tagB
    //   0x8281297C  idx = PrepareNewPrimitiveTestResultsList(1, tagA, tagB)   (r4 = 1, r5 <- r6, r6 <- r7)
    //   0x82812980  lSphere = *lpSphere (two ld/std to sp+0x60; the kernel gets the COPY)
    //   0x828129AC  v13 = vspltw(sphere, 3) = GetRadius()
    //   0x828129B0  min = sphere - v13 (vsubfp), 0x828129B4 max = sphere + v13 (vaddfp), ALL FOUR lanes
    //   0x828129C4  n = lpSpatialData->RunQuery(lSphereBoundingBox)
    //   per i < n   leaf = GetLeafNodes()[GetOutputQueryBuffer()[i]] (+0x48 / +0x58, re-read per pass):
    //     0x82812A18..0x82812A40  leaf.max >= box.min & box.max >= leaf.min (two vcmpgefp, a vand,
    //                 vpermwi128 0x4B / 0x87, two vand, vspltw 0) -- x/y/z, LeafOverlapsBoxXYZ above;
    //                 all-zero -> next leaf
    //     0x82812A60  TestSpherePolygonSoup(leaf.mpPolygonSoup (+0x20), &lSphere); `vcmpeqfp128. v1,
    //                 zero` all-equal -> next leaf, else 0x82812AB0: the list's count = 1 and RETURN
    //   0x82812A88  none: the list's count = 0 (`sth r29 (0), 0xC`)
    //   return      idx (`mr r3, r24`)
    // No result RECORD is ever written: the answer is the count alone, which is all its one caller
    // (ProcessVolumeTestDeepest, `lhz 0xC` of GetResultList's copy) reads.
    // =============================================================================================
    u16 BaseCollisionGenerator::TestSphereAgainstPolySoupList(const CgsGeometric::Sphere*              lpSphere,
                                                              CgsGeometric::PolygonSoupListSpatialMap* lpSpatialData,
                                                              u32                                      luUserTagA,
                                                              u16                                      lu16UserTagB)
    {
        const u16 lu16ResultListIndex = static_cast<u16>(
            PrepareNewPrimitiveTestResultsList(1, luUserTagA, lu16UserTagB));   // :817
        CollisionResultList* lpList = mapCollisionResultLists[lu16ResultListIndex];

        const CgsGeometric::Sphere lSphere = *lpSphere;                          // :822

        CgsGeometric::AxisAlignedBox lSphereBoundingBox;                         // :823
        lSphereBoundingBox.mMin = lSphere.GetPosition() - lSphere.GetRadius();
        lSphereBoundingBox.mMax = lSphere.GetPosition() + lSphere.GetRadius();

        const s32 liNumSoups = lpSpatialData->RunQuery(lSphereBoundingBox);      // :837

        for (s32 liSoup = 0; liSoup < liNumSoups; ++liSoup)                      // :834
        {
            const CgsGeometric::PolygonSoupLeafNode* lpSpacialNode =             // :843
                &lpSpatialData->GetLeafNodes()[lpSpatialData->GetOutputQueryBuffer()[liSoup]];

            if (!LeafOverlapsBoxXYZ(lpSpacialNode->mBox, lSphereBoundingBox))
            {
                continue;
            }

            if (CgsGeometric::TestSpherePolygonSoup(*lpSpacialNode->mpPolygonSoup, lSphere).GetBool())
            {
                lpList->SetNumResults(1);                                        // 0x82812AB0
                return lu16ResultListIndex;
            }
        }

        lpList->SetNumResults(0);                                                // 0x82812A88
        return lu16ResultListIndex;
    }
}
}
