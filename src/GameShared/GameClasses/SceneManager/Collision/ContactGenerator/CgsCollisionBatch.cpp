#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionBatch.h"
#include "SDKs/EATech/eajobs/job_types.h" // EA::Jobs::JOB_ENVIRONMENT_LOCAL, EA::Jobs::Param
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsFillTriangleCacheStreamJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsLineWithPolySoupListJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsLineWithTriangleListStreamJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsPrimitiveListWithTriangleListStreamJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsPrimitiveListWithTriangleListJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsSphereListWithSphereListJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsSphereListWithTriangleListJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsSweptSphereListWithTriangleListJobDesc.h"

// GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionBatch.cpp
//
// SetupJob @ X360 0x82810508. Wire the embedded EA::Jobs::Job (mJob, first member) to
// run the contact generator over the freshly prepared descriptor, then hand the
// ready-to-add Job* back to the caller (BaseCollisionGenerator::Collide*). Everything
// is driven by name, exactly as the committed sibling DecompressionJobInterface does:
// Clear() resets the job, SetName() names it, SetCode(JOB_ENVIRONMENT_LOCAL, entry, 0)
// points its entry at the local ContactGeneratorEntry function, SetData attaches the
// descriptor block (mJobDescription @ CollisionBatch+0x350, 256-byte job-data slot),
// and SetCodeRecycle(CODE_RECYCLE_ON) enables code recycling. mJob is at +0 so
// &mJob == this and the asm returns r31 (this) as the Job*.

// ⭐⭐ DEFECT FIXED 2026-08-19 (wave Q6, cluster B). This declaration used to sit INSIDE
// `namespace CgsSceneManager { namespace CgsCollision {` below, which made it a DIFFERENT SYMBOL
// from the function that actually exists:
//     declared   ?ContactGeneratorEntry@CgsCollision@CgsSceneManager@@YAXUParam@Jobs@EA@@000@Z
//     defined    ?ContactGeneratorEntry@@YAXUParam@Jobs@EA@@000@Z
//                (GameShared/Jobs/ContactGenerator/ContactGenerator.cpp:64, GLOBAL scope, MOUNTED
//                 at tools/build/build_game_exe.bat:1122)
// MEASURED, not reasoned: `dumpbin /SYMBOLS` on this TU's object emitted the namespace-qualified
// UNDEF verbatim (scratchpad/waveQ6/probe_worldc/obj/). Taking `&ContactGeneratorEntry` therefore
// asked the linker for a function nobody defines -- which is exactly why the bat's `rem` at :1014
// says this TU "stays UNMOUNTED: its only body, CollisionBatch::SetupJob, references the absent
// ContactGeneratorEntry". That `rem` IS STALE: the entry point is not absent, it was being named
// in the wrong scope. The sibling CgsCollisionGenerator_CollideStreams.cpp:84 already declares it
// correctly at global scope, which is why THAT TU links.
// ⚠️ CONSEQUENCE FOR THE CONDUCTOR: with this fixed, CgsCollisionBatch.cpp is mountable, and
// wave Q6's BaseCollisionGenerator::CollidePrimitiveListAgainstTriangleList body (which the
// console builds by calling SetupJob out of line) NEEDS it mounted. Exact echo line + the stale
// `rem` are in the wave report.
void ContactGeneratorEntry(EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param);

// The polygon-soup tester job entry SetupPolySoupJob wires (GameShared/Jobs/PolygonSoupTester/PolygonSoupTester.cpp; ARTIST 0x829157B8,
// loaded as the SetCode argument at 0x82810E08..0x82810E10 in RunFillTriangleCacheStream).
void PolygonSoupTesterEntry(EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param);

// DWARF CgsCollisionBatch.cpp:365; the PS3 PreparePrimitiveListAgainstTriangleList reads it under this name (:375). ARTIST 0x82F310B0 = 1, in
// initialised data, read once (0x828142A8).
bool _gbUseOptimizedBoxTests = true;

namespace CgsSceneManager
{
namespace CgsCollision
{

// CgsCollisionBatch.cpp:448 / X360 0x82810508
EA::Jobs::Job* CollisionBatch::SetupJob()
{
    mJob.Clear();
    mJob.SetName("CollisionBatch");
    mJob.SetCode(EA::Jobs::JOB_ENVIRONMENT_LOCAL,
                 reinterpret_cast<const void*>(&ContactGeneratorEntry), 0);
    mJob.SetData(mJobDescription.GetBuffer(),
                 static_cast<int>(CollisionJobDescriptionStorage::KU_CONSOLE_BYTES));
    mJob.SetCodeRecycle(EA::Jobs::EntryPoint::CODE_RECYCLE_ON);
    return &mJob;
}

// CgsCollisionBatch.cpp:468: SetupJob's body over PolygonSoupTesterEntry (DWARF calls SetName, SetCode, SetCodeRecycle).
EA::Jobs::Job* CollisionBatch::SetupPolySoupJob()
{
    mJob.Clear();
    mJob.SetName("CollisionBatch");
    mJob.SetCode(EA::Jobs::JOB_ENVIRONMENT_LOCAL,
                 reinterpret_cast<const void*>(&PolygonSoupTesterEntry), 0);
    mJob.SetData(mJobDescription.GetBuffer(),
                 static_cast<int>(CollisionJobDescriptionStorage::KU_CONSOLE_BYTES));
    mJob.SetCodeRecycle(EA::Jobs::EntryPoint::CODE_RECYCLE_ON);
    return &mJob;
}

// The Prepare*Stream members (CgsCollisionBatch.cpp:127 .. :393): each seats the batch's descriptor for one stream test through the
// descriptor's own Prepare (PS3 CgsCollisionBatch.cpp: `addi this,this,0x370 ; bl <desc>::Prepare`, then `return true`).
bool CollisionBatch::PrepareFillTriangleCacheStream(const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialData,
                                                    CgsMemory::SimpleDataStreamProducer*           lpStream)
{
    static_cast<FillTriangleCacheStreamJobDesc*>(mJobDescription.GetBuffer())->Prepare(lpSpatialData, lpStream);   // :129
    return true;                                                                                                  // :131
}

bool CollisionBatch::PrepareLineWithPolySoupStream(const CgsGeometric::PolygonSoupListSpatialMap* lpSpatialData,
                                                   CgsMemory::SimpleDataStreamProducer*           lpStream,
                                                   s32                                            liMaxResultsPerLine,
                                                   bool                                           lbTestNearest,
                                                   bool                                           lbTestDoubleSided)
{
    static_cast<LineWithPolySoupStreamJobDesc*>(mJobDescription.GetBuffer())->Prepare(
        lpSpatialData, lpStream, liMaxResultsPerLine, lbTestNearest, lbTestDoubleSided);                          // :175
    return true;                                                                                                  // :178
}

// The PS3 body asserts `lpStream != NULL` first (CgsCollisionBatch.cpp:149); ARTIST's inlined copy in RunLineWithTriangleListStream
// (0x82810F40..0x82810F54) holds no such assert after the dispatcher's own :633 one, so none is written here.
bool CollisionBatch::PreparepLineWithTriangleListStream(CgsMemory::SimpleDataStreamProducer* lpStream)
{
    static_cast<LineWithTriangleListStreamJobDesc*>(mJobDescription.GetBuffer())->Prepare(lpStream);              // :151
    return true;                                                                                                  // :153
}

bool CollisionBatch::PrepareSphereListWithTriangleListStream(CgsMemory::SimpleDataStreamProducer* lpStream,
                                                             CgsDev::DebugRenderStreamReader*     lpDebugStream)
{
    static_cast<SphereListWithTriangleListStreamJobDesc*>(mJobDescription.GetBuffer())->Prepare(lpStream, lpDebugStream); // :241
    return true;                                                                                                  // :243
}

bool CollisionBatch::PrepareSweptSphereListWithTriangleListStream(CgsMemory::SimpleDataStreamProducer* lpStream,
                                                                  CgsDev::DebugRenderStreamReader*     lpDebugStream)
{
    static_cast<SweptSphereListWithTriangleListStreamJobDesc*>(mJobDescription.GetBuffer())->Prepare(lpStream, lpDebugStream); // :285
    return true;                                                                                                  // :287
}

bool CollisionBatch::PrepareSphereListWithSphereListStream(CgsMemory::SimpleDataStreamProducer* lpStream)
{
    static_cast<SphereListWithSphereListStreamJobDesc*>(mJobDescription.GetBuffer())->Prepare(lpStream);           // :327
    return true;                                                                                                  // :329
}

// CgsCollisionBatch.cpp:371. ARTIST expands it in CollidePrimitiveListAgainstTriangleList (0x828142CC..0x828142F0).
bool CollisionBatch::PreparePrimitiveListAgainstTriangleList(const PrimitivePairList* lpPrimitiveList, const TriangleList* lpTriangleList,
                                                             CollisionResultList* lpResultList, bool lbAllowOptimisedBoxTests)
{
    static_cast<PrimitiveListWithTriangleListJobDesc*>(mJobDescription.GetBuffer())->Prepare(
        lpPrimitiveList, lpTriangleList, lpResultList, _gbUseOptimizedBoxTests && lbAllowOptimisedBoxTests);
    return true;
}

bool CollisionBatch::PreparePrimitiveListWithTriangleListStream(CgsMemory::SimpleDataStreamProducer* lpStream)
{
    static_cast<PrimitiveListWithTriangleListStreamJobDesc*>(mJobDescription.GetBuffer())->Prepare(lpStream);      // :395
    return true;                                                                                                  // :397
}

}
}
