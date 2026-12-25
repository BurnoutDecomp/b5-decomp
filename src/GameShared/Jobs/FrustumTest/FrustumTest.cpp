#include "GameShared/Jobs/FrustumTest/FrustumTest.h"
#include "GameShared/Jobs/CgsJobAssertBuffer.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SDKs/EATech/eajobs/job_types.h"
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/SpatialPartitions/CgsLooseOctree.h"

#include <cstddef>  // offsetof
#include <cstring>  // std::memcpy (models the Xbox XMemCpy / VMX block copies)
#include <vectorintrinsics.h>
#include "GameShared/GameClasses/Core/CgsAssert.h"                  // CGS_ASSERT
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"  // CgsGeometric::Sphere

// Byte-offset pins: the operator= asm (0x82BDF950) attests these exact region boundaries.
namespace
{
    CGS_STATIC_ASSERT((sizeof(CgsGeometric::Frustum) == 0x80), "Frustum must be 128 bytes");
    CGS_STATIC_ASSERT((offsetof(CgsSceneManager::FrustumJobQueryInfo, maViewProjection) == 0x500),
                  "maViewProjection must be at +0x500");
    CGS_STATIC_ASSERT((offsetof(CgsSceneManager::FrustumJobQueryInfo, max32EntityTypeFlags) == 0x780),
                  "max32EntityTypeFlags must be at +0x780");
    CGS_STATIC_ASSERT((offsetof(CgsSceneManager::FrustumJobQueryInfo, muNumQueries) == 0x7A8),
                  "muNumQueries must be at +0x7A8");

    // FrustumTestJobData pins (operator= @0x82BDFC48 attests these exact region boundaries).
    CGS_STATIC_ASSERT((offsetof(CgsSceneManager::FrustumTestJobData, mQueryInfo) == 0x20),
                  "mQueryInfo must be at +0x20");
    CGS_STATIC_ASSERT((offsetof(CgsSceneManager::FrustumTestJobData, mpResultBuffer) == 0x7D0),
                  "mpResultBuffer must be at +0x7D0");
}

namespace CgsSceneManager
{
#define CGS_ARTIST_FRUSTUM_JOB_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\jobs\\frustumtest\\FrustumTestJob.h"
    // 0x82BDF7B8 and 0x82BDF848: resolve and enqueue entity indices.
    SpatialPartitionEntityNode& FrustumTestJob::GetEntityNode(u16 lu16Entity)
    {
        if (lu16Entity >= SpatialPartition::KI_MAX_NUM_ENTITIES)
        {
            CGS_JOB_ASSERT_LOG(CGS_ARTIST_FRUSTUM_JOB_FILE, 317, "luIndex < KI_MAX_NUM_ENTITIES");
            CGS_JOB_ASSERT_BREAK();
            CGS_JOB_ASSERT_LOG(CGS_ARTIST_FRUSTUM_JOB_FILE, 317, "luIndex < KI_MAX_NUM_ENTITIES");
            CGS_JOB_ASSERT_BREAK();
        }
        return mpEntityArray[lu16Entity];
    }

    void FrustumTestJob::PushEntityForTesting(u16 lu16Entity)
    {
        if (lu16Entity >= SpatialPartition::KI_MAX_NUM_ENTITIES)
        {
            CGS_JOB_ASSERT_LOG(CGS_ARTIST_FRUSTUM_JOB_FILE, 329, "lu16Index<KI_MAX_NUM_ENTITIES");
            CGS_JOB_ASSERT_BREAK();
            CGS_JOB_ASSERT_LOG(CGS_ARTIST_FRUSTUM_JOB_FILE, 329, "lu16Index<KI_MAX_NUM_ENTITIES");
            CGS_JOB_ASSERT_BREAK();
        }
        if (muNumEntitiesToTest >= SpatialPartition::KI_MAX_NUM_ENTITIES)
        {
            CGS_JOB_ASSERT_LOG(CGS_ARTIST_FRUSTUM_JOB_FILE, 330, "muNumEntitiesToTest<KI_MAX_NUM_ENTITIES");
            CGS_JOB_ASSERT_BREAK();
            CGS_JOB_ASSERT_LOG(CGS_ARTIST_FRUSTUM_JOB_FILE, 330, "muNumEntitiesToTest<KI_MAX_NUM_ENTITIES");
            CGS_JOB_ASSERT_BREAK();
        }
        mau16EntitiesToTest[muNumEntitiesToTest] = lu16Entity;
        ++muNumEntitiesToTest;
    }

    // CgsSceneManager::FrustumTestJob::Execute, ARTIST 0x82BE0158: every query of the job in turn. It takes the query's matrix,
    // frustum and type mask, opens its run in the result buffer, walks the octree from the root, tests the entities gathered on
    // the way and closes the run.
    void FrustumTestJob::Execute(const FrustumTestJobData& lrJobData)
    {
        mJobData = lrJobData;
        mpNodeEntityInfoArray = mJobData.mpRootNodeInfo;
        mpEntityArray = mJobData.mpEntityArray;

        for (u32 luQuery = 0; luQuery < mJobData.mQueryInfo.muNumQueries; ++luQuery)
        {
            mCurrentViewProjection = mJobData.mQueryInfo.maViewProjection[luQuery];
            mCurrentFrustum = mJobData.mQueryInfo.maFrustum[luQuery];
            mxCurrentEntityTypeFlags = mJobData.mQueryInfo.max32EntityTypeFlags[luQuery];
            muNumEntitiesToTest = 0;

            if (mJobData.muNumNodes > KU_MAX_OCTREE_NODES)
            {
                CGS_JOB_ASSERT_LOG("D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\FrustumTest\\FrustumTestJob.cpp", 212, "KU_MAX_OCTREE_NODES >= mFrustumTestJobData.muNumNodes");
                CGS_JOB_ASSERT_BREAK();
                CGS_JOB_ASSERT_LOG("D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\FrustumTest\\FrustumTestJob.cpp", 212, "KU_MAX_OCTREE_NODES >= mFrustumTestJobData.muNumNodes");
                CGS_JOB_ASSERT_BREAK();
            }

            mJobData.mpResultBuffer->maQueryOffsets[mJobData.mpResultBuffer->muNumQueries] = mJobData.mpResultBuffer->muCurrentWriteOffset;
            FrustumTestRecursive(0);
            TestEntitiesBulk();

            JobCoarseResultBuffer* lpResultBuffer = mJobData.mpResultBuffer;
            if (lpResultBuffer->muNumQueries >= KU_JOB_BUFFER_MAX_NUM_QUERIES)
            {
                CGS_JOB_ASSERT_LOG("..\\..\\GameClasses\\SceneManager/SpatialPartitionModule/CgsJobCoarseResultBuffer.h", 113, "muNumQueries < KU_JOB_BUFFER_MAX_NUM_QUERIES");
                CGS_JOB_ASSERT_BREAK();
                CGS_JOB_ASSERT_LOG("..\\..\\GameClasses\\SceneManager/SpatialPartitionModule/CgsJobCoarseResultBuffer.h", 113, "muNumQueries < KU_JOB_BUFFER_MAX_NUM_QUERIES");
                CGS_JOB_ASSERT_BREAK();
            }
            ++lpResultBuffer->muNumQueries;
        }
    }

    // The body of LooseOctree::NodeInsideFrustumVp: the linker folded the two, both calls here go to 0x828B19E8.
    int FrustumTestJob::NodeInsideFrustumVp(LooseOctreeNode* lpNode, const Matrix44& lViewProjection) const
    {
        using rw::math::vpu::GetVecFloat_One;
        using rw::math::vpu::GetVector4_One;
        using rw::math::vpu::GetVector4_Zero;
        using rw::math::vpu::Mask4;

        const VecFloat lDimsX = lpNode->GetHalfDimensions().GetX();
        const VecFloat lDimsY = lpNode->GetHalfDimensions().GetY();
        const VecFloat lDimsZ = lpNode->GetHalfDimensions().GetZ();
        const Vector4 I = lViewProjection.GetRow(0) * lDimsX;
        const Vector4 J = lViewProjection.GetRow(1) * lDimsY;
        const Vector4 K = lViewProjection.GetRow(2) * lDimsZ;
        const Vector4 T = Vector4(lpNode->GetPosition(), GetVecFloat_One()) * lViewProjection;
        const VecFloat IW = I.GetW();
        const VecFloat JW = J.GetW();
        const VecFloat KW = K.GetW();
        const VecFloat TW = T.GetW();

        const Vector4 lOffsetForMinimum = Abs(I - IW) + Abs(J - JW) + Abs(K - KW);
        const Vector4 lOffsetForMaximum = Abs(I + IW) + Abs(J + JW) + Abs(K + KW);
        Mask4 lvIsAllOutsidePositive = CompGreaterThan(T - TW, lOffsetForMinimum);
        Mask4 lvIsAllOutsideNegative = CompLessThan(T + TW, -lOffsetForMaximum);
        Mask4 lvIsAllOutsideAny = Or(lvIsAllOutsidePositive, lvIsAllOutsideNegative);
        Mask4 lvIsAnyOutsidePositive = CompGreaterThan(T - TW, -lOffsetForMinimum);
        Mask4 lvIsAnyOutsideNegative = CompLessThan(T + TW, lOffsetForMaximum);
        Mask4 lvIsAnyOutsideAny = Or(lvIsAnyOutsidePositive, lvIsAnyOutsideNegative);

        Vector4 lvAllOutsideResult = Select(lvIsAllOutsideAny, GetVector4_One(), GetVector4_Zero());
        Vector4 lvAnyOutsideResult = Select(lvIsAnyOutsideAny, GetVector4_One(), GetVector4_Zero());
        bool lbAllOutside = lvAllOutsideResult == GetVector4_Zero();
        bool lbAnyOutside = lvAnyOutsideResult == GetVector4_Zero();
        if (!lbAllOutside)
            return E_INTERSECTIONRESULT_OUTSIDE;
        return lbAnyOutside ? E_INTERSECTIONRESULT_INSIDE : E_INTERSECTIONRESULT_PARTIAL;
    }

    // CgsSceneManager::FrustumTestJob::FrustumTestRecursive, ARTIST 0x82BDFFC8: a node inside the frustum hands its whole subtree
    // to TrivialAcceptRecursive; a node that crosses it queues its own entities and visits the children whose subtree holds
    // a wanted type. The fourth child's call is the loop back to 0x82BE0008.
    void FrustumTestJob::FrustumTestRecursive(u16 lu16NodeIndex)
    {
        LooseOctreeNode* lpNode = &mJobData.mpRootNode[lu16NodeIndex];
        int liResult = NodeInsideFrustumVp(lpNode, mCurrentViewProjection);
        if (liResult == E_INTERSECTIONRESULT_INSIDE)
        {
            TrivialAcceptRecursive(lpNode);
            return;
        }
        if (liResult != E_INTERSECTIONRESULT_PARTIAL)
        {
            return;
        }

        if ((lpNode->mxNodeEntityFlags & mxCurrentEntityTypeFlags) != 0 && lpNode->mEntityList.CountElements() > 0)
        {
            u16 lu16Entity = lpNode->mEntityList.GetHeadIndex();
            while (lu16Entity != 0xFFFF)
            {
                SpatialPartitionEntityNode& lrEntityNode = GetEntityNode(lu16Entity);
                if ((lrEntityNode->mxTypeFlags & mxCurrentEntityTypeFlags) != 0)
                {
                    PushEntityForTesting(lu16Entity);
                }
                lu16Entity = lrEntityNode.GetNextIndex();
            }
        }

        if (lpNode->HasChildren())
        {
            u16 lu16FirstChild = lpNode->GetFirstChildIndex();
            LooseOctreeNodeEntityInfo* lpChildInfo = &mpNodeEntityInfoArray[lu16FirstChild];
            if ((lpChildInfo[0].mxSubTreeEntityFlags & mxCurrentEntityTypeFlags) != 0)
            {
                FrustumTestRecursive(lu16FirstChild);
            }
            if ((lpChildInfo[1].mxSubTreeEntityFlags & mxCurrentEntityTypeFlags) != 0)
            {
                FrustumTestRecursive(lu16FirstChild + 1);
            }
            if ((lpChildInfo[2].mxSubTreeEntityFlags & mxCurrentEntityTypeFlags) != 0)
            {
                FrustumTestRecursive(lu16FirstChild + 2);
            }
            if ((lpChildInfo[3].mxSubTreeEntityFlags & mxCurrentEntityTypeFlags) != 0)
            {
                FrustumTestRecursive(lu16FirstChild + 3);
            }
        }
    }

    // CgsSceneManager::FrustumTestJob::TestEntitiesBulk, ARTIST 0x82BDFE70: Frustum::IsSphereInFrustum on every queued entity
    // (expanded, on a copy of its sphere). Bit 0 of the job's debug mode turns the pass off.
    void FrustumTestJob::TestEntitiesBulk()
    {
        if ((mJobData.miDebugMode & 1) == 0)
        {
            for (u32 luEntity = 0; luEntity < muNumEntitiesToTest; ++luEntity)
            {
                u16 lu16Entity = mau16EntitiesToTest[luEntity];
                CgsGeometric::Sphere lSphere = mJobData.mpEntityBoundingSphereArray[lu16Entity];
                if (mCurrentFrustum.IsSphereInFrustum(lSphere))
                {
                    JobCoarseResultBuffer* lpResultBuffer = mJobData.mpResultBuffer;
                    lpResultBuffer->mpu16Buffer[lpResultBuffer->muCurrentWriteOffset] = lu16Entity;
                    ++lpResultBuffer->maQueryNumResults[lpResultBuffer->muNumQueries];
                    ++lpResultBuffer->muCurrentWriteOffset;
                }
            }
            muNumEntitiesToTest = 0;
        }
    }

    // CgsSceneManager::FrustumTestJob::TrivialAcceptRecursive, ARTIST 0x82BDFCD8: a node inside the frustum. Its entities of a
    // wanted type are results without a test, and so are its children's; the fourth child's call is the loop back to 0x82BDFCEC.
    void FrustumTestJob::TrivialAcceptRecursive(LooseOctreeNode* lpNode)
    {
        if ((lpNode->mxNodeEntityFlags & mxCurrentEntityTypeFlags) != 0 && lpNode->mEntityList.CountElements() > 0)
        {
            u16 lu16Entity = lpNode->mEntityList.GetHeadIndex();
            while (lu16Entity != 0xFFFF)
            {
                SpatialPartitionEntityNode& lrEntityNode = GetEntityNode(lu16Entity);
                if ((lrEntityNode->mxTypeFlags & mxCurrentEntityTypeFlags) != 0)
                {
                    JobCoarseResultBuffer* lpResultBuffer = mJobData.mpResultBuffer;
                    lpResultBuffer->mpu16Buffer[lpResultBuffer->muCurrentWriteOffset] = lu16Entity;
                    ++lpResultBuffer->maQueryNumResults[lpResultBuffer->muNumQueries];
                    ++lpResultBuffer->muCurrentWriteOffset;
                }
                lu16Entity = lrEntityNode.GetNextIndex();
            }
        }

        if (lpNode->HasChildren())
        {
            u16 lu16FirstChild = lpNode->GetFirstChildIndex();
            LooseOctreeNodeEntityInfo* lpChildInfo = &mpNodeEntityInfoArray[lu16FirstChild];
            if ((lpChildInfo[0].mxSubTreeEntityFlags & mxCurrentEntityTypeFlags) != 0)
            {
                TrivialAcceptRecursive(&mJobData.mpRootNode[lu16FirstChild]);
            }
            if ((lpChildInfo[1].mxSubTreeEntityFlags & mxCurrentEntityTypeFlags) != 0)
            {
                TrivialAcceptRecursive(&mJobData.mpRootNode[lu16FirstChild + 1]);
            }
            if ((lpChildInfo[2].mxSubTreeEntityFlags & mxCurrentEntityTypeFlags) != 0)
            {
                TrivialAcceptRecursive(&mJobData.mpRootNode[lu16FirstChild + 2]);
            }
            if ((lpChildInfo[3].mxSubTreeEntityFlags & mxCurrentEntityTypeFlags) != 0)
            {
                TrivialAcceptRecursive(&mJobData.mpRootNode[lu16FirstChild + 3]);
            }
        }
    }
}

// ARTIST 0x82BDF680: the second local-job parameter is the persistent payload.
namespace EA { namespace Thread { void* GetThreadId(); } }
namespace CgsSceneManager
{
    // ARTIST 0x83299F80: six worker contexts, selected by the native job thread ID.
    FrustumTestJob gaFrustumTestJobs[6];
}

void FrustumTestEntry(EA::Jobs::Param, EA::Jobs::Param lData,
                      EA::Jobs::Param, EA::Jobs::Param)
{
    const u64 luThreadId = static_cast<u64>(reinterpret_cast<u32>(EA::Thread::GetThreadId()));
    const u64 luIndex = (luThreadId - 0xF8000088ull) >> 2;
    if (luIndex >= 6)
    {
        CgsDev::StrStream lMessage(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
        const EA::Thread::ThreadId lReportedThreadId = EA::Thread::GetThreadId();
        lMessage << "SPU Id out of range: " << static_cast<u64>(reinterpret_cast<uintptr_t>(lReportedThreadId)) << "\n";
        const char* lpcSource = "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\FrustumTest\\FrustumTest.cpp";
        CGS_JOB_ASSERT_LOG(lpcSource, 58, lMessage.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(lpcSource, 58, lMessage.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
    }
    CgsSceneManager::gaFrustumTestJobs[static_cast<u32>(luIndex)].Execute(
        *static_cast<const CgsSceneManager::FrustumTestJobData*>(lData.mpValue));
}

#undef CGS_ARTIST_FRUSTUM_JOB_FILE
