// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. SceneManagerDebugComponent::DrawCachedObjectSpheres 0x828C2B80): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerDebugComponent.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                                           // CGS_ASSERT
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"  // the 3D draws
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"                     // triangle-test monitor
#include "GameShared/GameClasses/Geometric/Intersection/CgsTriangleSphere.h"                  // swept sphere / Triangle4 test
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"                             // cached Sphere payload
#include "GameShared/GameClasses/Geometric/Primitives/CgsSweptSphere.h"                      // SweptSphere
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerModule.h"                       // entity + volume managers
#include "GameShared/GameClasses/SceneManager/CacheManager/CgsTriangleCacheManager.h"         // cached slots and triangle batches
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"                        // four-lane cached triangle batches
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstance.h"                           // VolumeInstance
#include "SDKs/EATech/rwcollision/volume_debug_access.h"                                     // rw::collision::Volume
#include "rw/rwcore_structs.h"                                                               // rw::RGBA
#include "SDKs/EATech/include/rw/math/vpu/detail/matrix44_operation_platform_inline.h"           // Transpose(Matrix44)
#include "rw/math/vpu/matrix44affine_operation.h"                                            // TransformPoint / operator*
#include "GameShared/GameClasses/System/Timer/CgsTimeUtils.h"

#define CGS_ARTIST_CGSSCENEMANAGERDEBUGCOMPONENT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsSceneManagerDebugComponent.cpp"
// CgsSceneManager::SceneManagerDebugComponent -- GetName, DrawPrimitives and the collision-volume
// draw it drives.

namespace CgsSceneManager
{
    namespace
    {
        // ARTIST dword_82F33F60: Construct stores the Triangle-Sphere test monitor handle here.
        s32 siTriangleTestPerfMon = -1;
    }

    // DWARF CgsSceneManagerDebugComponent.cpp:55 / :56, ARTIST 0x82F33FC0 / 0x82F33FC4.
    const rw::RGBA K_CACHED_TRIANGLE_COLOUR(0, 0, 255, 128);
    const rw::RGBA K_NON_CACHED_TRIANGLE_COLOUR(0, 255, 0, 128);

    const char* SceneManagerDebugComponent::GetName() const
    {
        return "Scene manager";
    }

    // @ X360 0x828B6658. The first call is the base CgsDev::DebugComponent::Construct (CgsDebugComponent.cpp:51,
    // an empty body ARTIST folds into 0x8284CB38; ARTIST 0x828B666C); the offset's zero is DWARF's
    // Vector3Template<float>::SetZero (the three stfs at 0x828B66B8..0x828B66C0).
    void SceneManagerDebugComponent::Construct(const SceneManagerModule* lpSceneManagerModule)
    {
        CgsDev::DebugComponent::Construct();
        mpSceneManagerModule = lpSceneManagerModule;
        mfPadding = 0.3f;
        mbDrawTriangleTest = false;
        mbDrawPadding = false;
        mfTriangleScale = 1.0f;
        mTriangleOffset.SetZero();

        siTriangleTestPerfMon = CgsDev::PerfMonCpu::AddMonitor(
            "Triangle-Sphere test", CgsDev::E_PMP_17, false, 80.0f, true);

        mbDrawCachedTriangles = false;
        mbDrawCacheSpheres = false;
        mbDrawNonCachedTriangles = false;
        mbDrawNonCachedSpheres = false;
        mbDrawCollisionVolumes = false;
        miTestsToExecute = 1000;
        miTotalCycles = 1;
        miCyclesPerCall = 1;
        miCyclesPerTriangle = 1;
    }

    // @ X360 0x828AB500. The component resets the same statistics cells that scene-query
    // producers update and the OnActivate page exposes as read-only variables.
    void SceneManagerDebugComponent::Update()
    {
        SceneManagerModule::ResetDebugPageCounters();
    }

    // @ X360 0x828D04E8. Preserve dispatch order. The target returns directly from the
    // triangle-test branch; it stores the current camera position only when that test is off.
    void SceneManagerDebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpRender)
    {
        CGS_ASSERT_AT(lpRender != NULL, "lpDisplay != NULL", CGS_ARTIST_CGSSCENEMANAGERDEBUGCOMPONENT_FILE, 193);

        if (mbDrawCachedTriangles)
            DrawCachedObjectTriangles(lpRender);
        if (mbDrawCacheSpheres)
            DrawCachedObjectSpheres(lpRender);
        if (mbDrawCollisionVolumes)
            DrawPrimitives(lpRender);
        if (mbDrawTriangleTest)
        {
            DrawTriangleTest(lpRender);
        }
        else
        {
            mInitialCameraPosition = lpRender->GetCameraPosition();
        }
    }

    // ARTIST 0x828C2E70 (DWARF :611). One swept sphere against a batch of four equal triangles, run and timed miTestsToExecute times, then the
    // sphere, its padded copy and the four results.
    void SceneManagerDebugComponent::DrawTriangleTest(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        lpDisplay->SetZTestEnable(CgsDev::Debug3DImmediateRender::E_ZTEST_OFF);
        lpDisplay->SetZTestEnable(CgsDev::Debug3DImmediateRender::E_ZTEST_ON);
        lpDisplay->SetZTestEnable(CgsDev::Debug3DImmediateRender::E_ZTEST_OFF);
        lpDisplay->SetZTestEnable(CgsDev::Debug3DImmediateRender::E_ZTEST_ON);

        Vector3 lTriangleNormal0;
        Vector3 lContactNormal0;
        Vector3Plus lSphereContactPoint0;
        Vector3Plus lTriangleContactPoint0;
        Vector3 lTriangleNormal1;
        Vector3 lContactNormal1;
        Vector3Plus lSphereContactPoint1;
        Vector3Plus lTriangleContactPoint1;
        Vector3 lTriangleNormal2;
        Vector3 lContactNormal2;
        Vector3Plus lSphereContactPoint2;
        Vector3Plus lTriangleContactPoint2;
        Vector3 lTriangleNormal3;
        Vector3 lContactNormal3;
        Vector3Plus lSphereContactPoint3;
        Vector3Plus lTriangleContactPoint3;

        CgsGeometric::SweptSphere lTestSphere;
        lTestSphere.Set(Vector3(rw::math::vpu::GetVecFloat_Half(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Half()), rw::math::vpu::GetVecFloat_Half(),
                        rw::math::vpu::Normalize(Vector3(0.0f, -1.0f, 0.0f)), rw::math::vpu::GetVecFloat_One());

        CgsGeometric::Triangle4 lTriangles;
        lTriangles.mVertex0X.Set(mTriangleOffset.GetX(), mTriangleOffset.GetX(), mTriangleOffset.GetX(), mTriangleOffset.GetX());
        lTriangles.mVertex0Y.Set(mTriangleOffset.GetY(), mTriangleOffset.GetY(), mTriangleOffset.GetY(), mTriangleOffset.GetY());
        lTriangles.mVertex0Z.Set(mTriangleOffset.GetZ(), mTriangleOffset.GetZ(), mTriangleOffset.GetZ(), mTriangleOffset.GetZ());
        lTriangles.mVertex1X.Set(mTriangleOffset.GetX(), mTriangleOffset.GetX(), mTriangleOffset.GetX(), mTriangleOffset.GetX());
        lTriangles.mVertex1Y.Set(mTriangleOffset.GetY(), mTriangleOffset.GetY(), mTriangleOffset.GetY(), mTriangleOffset.GetY());
        lTriangles.mVertex1Z.Set(mTriangleOffset.GetZ() + mfTriangleScale, mTriangleOffset.GetZ() + mfTriangleScale,
                                 mTriangleOffset.GetZ() + mfTriangleScale, mTriangleOffset.GetZ() + mfTriangleScale);
        lTriangles.mVertex2X.Set(mTriangleOffset.GetX() + mfTriangleScale, mTriangleOffset.GetX() + mfTriangleScale,
                                 mTriangleOffset.GetX() + mfTriangleScale, mTriangleOffset.GetX() + mfTriangleScale);
        lTriangles.mVertex2Y.Set(mTriangleOffset.GetY(), mTriangleOffset.GetY(), mTriangleOffset.GetY(), mTriangleOffset.GetY());
        lTriangles.mVertex2Z.Set(mTriangleOffset.GetZ(), mTriangleOffset.GetZ(), mTriangleOffset.GetZ(), mTriangleOffset.GetZ());
        lTriangles.mValidMasks.SetFalse();
        lTriangles.mValidMasks = rw::math::vpu::Not(lTriangles.mValidMasks);
        lTriangles.mSurfaceTags.SetZero();
        lTriangles.mEdge0Cosigns.SetZero();
        lTriangles.mEdge1Cosigns.SetZero();
        lTriangles.mEdge2Cosigns.SetZero();

        rw::math::vpu::Mask4 lIntersect;

        CgsDev::PerfMonCpu::StartMonitor(siTriangleTestPerfMon);

        u64 luStartTicks = CgsSystem::GetSystemTimerBaseTime();
        for (s32 liIndex = 0; liIndex < miTestsToExecute; ++liIndex)
        {
            lIntersect = CgsGeometric::IntersectTriangle4SweptSphere(
                lTestSphere, lTriangles,
                lContactNormal0, lTriangleNormal0, lSphereContactPoint0, lTriangleContactPoint0,
                lContactNormal1, lTriangleNormal1, lSphereContactPoint1, lTriangleContactPoint1,
                lContactNormal2, lTriangleNormal2, lSphereContactPoint2, lTriangleContactPoint2,
                lContactNormal3, lTriangleNormal3, lSphereContactPoint3, lTriangleContactPoint3);
        }

        u64 luTicksToComplete = CgsSystem::GetSystemTimerBaseTime() - luStartTicks;
        u64 luTotalCycles = luTicksToComplete * 3200000000u / CgsSystem::GetSystemTimerFrequency();
        miTotalCycles = static_cast<s32>(luTotalCycles);
        miCyclesPerCall = miTotalCycles / miTestsToExecute;
        miCyclesPerTriangle = miCyclesPerCall / 4;

        CgsDev::PerfMonCpu::StopMonitor(siTriangleTestPerfMon);

        lpDisplay->DrawSphere(lTestSphere.GetPosition() + mInitialCameraPosition, lTestSphere.GetRadius(), rw::RGBA(255, 0, 0, 100));
        if (mbDrawPadding)
        {
            lpDisplay->DrawSphere(lTestSphere.GetPosition() + mInitialCameraPosition, lTestSphere.GetRadius() + mfPadding, rw::RGBA(0, 255, 0, 100));
        }

        DrawTriangle(lpDisplay, mInitialCameraPosition,
                     Vector3(lTriangles.mVertex0X.X(), lTriangles.mVertex0Y.X(), lTriangles.mVertex0Z.X()),
                     Vector3(lTriangles.mVertex1X.X(), lTriangles.mVertex1Y.X(), lTriangles.mVertex1Z.X()),
                     Vector3(lTriangles.mVertex2X.X(), lTriangles.mVertex2Y.X(), lTriangles.mVertex2Z.X()),
                     lIntersect.GetX(), lSphereContactPoint0.GetVector3(), lTriangleContactPoint0.GetVector3());
        DrawTriangle(lpDisplay, mInitialCameraPosition,
                     Vector3(lTriangles.mVertex0X.Y(), lTriangles.mVertex0Y.Y(), lTriangles.mVertex0Z.Y()),
                     Vector3(lTriangles.mVertex1X.Y(), lTriangles.mVertex1Y.Y(), lTriangles.mVertex1Z.Y()),
                     Vector3(lTriangles.mVertex2X.Y(), lTriangles.mVertex2Y.Y(), lTriangles.mVertex2Z.Y()),
                     lIntersect.GetY(), lSphereContactPoint1.GetVector3(), lTriangleContactPoint1.GetVector3());
        DrawTriangle(lpDisplay, mInitialCameraPosition,
                     Vector3(lTriangles.mVertex0X.Z(), lTriangles.mVertex0Y.Z(), lTriangles.mVertex0Z.Z()),
                     Vector3(lTriangles.mVertex1X.Z(), lTriangles.mVertex1Y.Z(), lTriangles.mVertex1Z.Z()),
                     Vector3(lTriangles.mVertex2X.Z(), lTriangles.mVertex2Y.Z(), lTriangles.mVertex2Z.Z()),
                     lIntersect.GetZ(), lSphereContactPoint2.GetVector3(), lTriangleContactPoint2.GetVector3());
        // ARTIST passes the third lane's result for the fourth triangle too (0x828C33DC, 0x828C3444).
        DrawTriangle(lpDisplay, mInitialCameraPosition,
                     Vector3(lTriangles.mVertex0X.W(), lTriangles.mVertex0Y.W(), lTriangles.mVertex0Z.W()),
                     Vector3(lTriangles.mVertex1X.W(), lTriangles.mVertex1Y.W(), lTriangles.mVertex1Z.W()),
                     Vector3(lTriangles.mVertex2X.W(), lTriangles.mVertex2Y.W(), lTriangles.mVertex2Z.W()),
                     lIntersect.GetZ(), lSphereContactPoint3.GetVector3(), lTriangleContactPoint3.GetVector3());
    }

    // ARTIST 0x828C2560 (DWARF :320). The cached triangles of every used slot: each batch of four is transposed into its corners and the lanes
    // in use are drawn.
    void SceneManagerDebugComponent::DrawCachedObjectTriangles(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        const TriangleCacheManager* lpTriCacheManager = &mpSceneManagerModule->mTriangleCacheManager;
        s32 liUsedSlot;

        for (liUsedSlot = lpTriCacheManager->mUsedCacheSlots.GetFirstNonZeroBit();
             liUsedSlot >= 0;
             liUsedSlot = lpTriCacheManager->mUsedCacheSlots.GetNextNonZeroBit(liUsedSlot))
        {
            CacheSlot* lpCacheSlot = &lpTriCacheManager->mpaCachedObjectSlots[liUsedSlot];
            s16 luTriangle;
            const CgsGeometric::Triangle4* lpaTriangles = lpTriCacheManager->GetTrianglesForCachedObject(liUsedSlot);

            for (luTriangle = 0; luTriangle < lpCacheSlot->miNumCachedTriangleBatches; ++luTriangle)
            {
                const CgsGeometric::Triangle4* lpTriangles = &lpaTriangles[luTriangle];

                rw::math::vpu::Matrix44 lAOSVertex1(lpTriangles->mVertex0X, lpTriangles->mVertex0Y, lpTriangles->mVertex0Z, rw::math::vpu::GetVector4_One());
                rw::math::vpu::Matrix44 lAOSVertex2(lpTriangles->mVertex1X, lpTriangles->mVertex1Y, lpTriangles->mVertex1Z, rw::math::vpu::GetVector4_One());
                rw::math::vpu::Matrix44 lAOSVertex3(lpTriangles->mVertex2X, lpTriangles->mVertex2Y, lpTriangles->mVertex2Z, rw::math::vpu::GetVector4_One());

                rw::math::vpu::Matrix44 lVertex1 = rw::math::vpu::Transpose(lAOSVertex1);
                rw::math::vpu::Matrix44 lVertex2 = rw::math::vpu::Transpose(lAOSVertex2);
                rw::math::vpu::Matrix44 lVertex3 = rw::math::vpu::Transpose(lAOSVertex3);

                if (lpTriangles->mValidMasks.GetX().GetBool())
                {
                    DrawCachedTriangle(lpDisplay, Vector3(lVertex1.xAxis.X(), lVertex1.xAxis.Y(), lVertex1.xAxis.Z()), Vector3(lVertex2.xAxis.X(), lVertex2.xAxis.Y(), lVertex2.xAxis.Z()), Vector3(lVertex3.xAxis.X(), lVertex3.xAxis.Y(), lVertex3.xAxis.Z()),
                                       K_CACHED_TRIANGLE_COLOUR);
                }
                if (lpTriangles->mValidMasks.GetY().GetBool())
                {
                    DrawCachedTriangle(lpDisplay, Vector3(lVertex1.yAxis.X(), lVertex1.yAxis.Y(), lVertex1.yAxis.Z()), Vector3(lVertex2.yAxis.X(), lVertex2.yAxis.Y(), lVertex2.yAxis.Z()), Vector3(lVertex3.yAxis.X(), lVertex3.yAxis.Y(), lVertex3.yAxis.Z()),
                                       K_CACHED_TRIANGLE_COLOUR);
                }
                if (lpTriangles->mValidMasks.GetZ().GetBool())
                {
                    DrawCachedTriangle(lpDisplay, Vector3(lVertex1.zAxis.X(), lVertex1.zAxis.Y(), lVertex1.zAxis.Z()), Vector3(lVertex2.zAxis.X(), lVertex2.zAxis.Y(), lVertex2.zAxis.Z()), Vector3(lVertex3.zAxis.X(), lVertex3.zAxis.Y(), lVertex3.zAxis.Z()),
                                       K_CACHED_TRIANGLE_COLOUR);
                }
                if (lpTriangles->mValidMasks.GetW().GetBool())
                {
                    DrawCachedTriangle(lpDisplay, Vector3(lVertex1.wAxis.X(), lVertex1.wAxis.Y(), lVertex1.wAxis.Z()), Vector3(lVertex2.wAxis.X(), lVertex2.wAxis.Y(), lVertex2.wAxis.Z()), Vector3(lVertex3.wAxis.X(), lVertex3.wAxis.Y(), lVertex3.wAxis.Z()),
                                       K_CACHED_TRIANGLE_COLOUR);
                }
            }
        }
    }

    // @ X360 0x828C2B80. Both radii come from the packed 16-byte sphere lanes in each used slot.
    // The target explicitly passes 0xFFFF0000 and 0xFF00FF00; the RGBA constructor's packed
    // representation preserves those exact words.
    void SceneManagerDebugComponent::DrawCachedObjectSpheres(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        const TriangleCacheManager* lpTriCacheManager = &mpSceneManagerModule->mTriangleCacheManager;   // :432
        s32 liUsedSlot;                                                                                   // :435
        CacheSlot* lpCacheSlot;                                                                           // :442

        for (liUsedSlot = lpTriCacheManager->mUsedCacheSlots.GetFirstNonZeroBit();
             liUsedSlot >= 0;
             liUsedSlot = lpTriCacheManager->mUsedCacheSlots.GetNextNonZeroBit(liUsedSlot))
        {
            lpCacheSlot = &lpTriCacheManager->mpaCachedObjectSlots[liUsedSlot];
            // colours: 0xFFFF0000 (0x828C2C58 r5 from lis r14,-1) and 0xFF00FF00 (0x828C2C84/0x828C2C94 lis -0x100, ori 0xFF00)
            lpDisplay->DrawHollowSphere(lpCacheSlot->mLastCachedSphere.GetPosition(),
                                        lpCacheSlot->mLastCachedSphere.GetRadius(),
                                        rw::RGBA(0x00u, 0x00u, 0xFFu, 0xFFu));
            lpDisplay->DrawHollowSphere(Vector3(lpCacheSlot->mInnerSpherePositionAndRadius.mV),
                                        lpCacheSlot->mInnerSpherePositionAndRadius.GetPlus(),
                                        rw::RGBA(0x00u, 0xFFu, 0x00u, 0xFFu));
        }
    }

    // @ X360 0x828AB9D0. Offset the triangle's three vertices 0.04 units along its normalized
    // face normal, then draw the expanded triangle as a white outline and a coloured solid.
    void SceneManagerDebugComponent::DrawCachedTriangle(CgsDev::Debug3DImmediateRender* lpDisplay,
                                                          const Vector3 lPoint1, const Vector3 lPoint2,
                                                          const Vector3 lPoint3, rw::RGBA lColour)
    {
        Vector3 lNormal = rw::math::vpu::NormalizeFast(rw::math::vpu::Cross(lPoint1 - lPoint2, lPoint1 - lPoint3));
        // ARTIST 0x828ABA1C loads 0.04f for all three vertex offsets.
        Vector3 laDisplTriPoints[3];
        laDisplTriPoints[0] = lPoint1 + rw::math::vpu::Mult(lNormal, 0.04f); // 0x82009B88
        laDisplTriPoints[1] = lPoint2 + rw::math::vpu::Mult(lNormal, 0.04f); // 0x82009B88
        laDisplTriPoints[2] = lPoint3 + rw::math::vpu::Mult(lNormal, 0.04f); // 0x82009B88

        lpDisplay->DrawHollowTriangle(laDisplTriPoints[0], laDisplTriPoints[1], laDisplTriPoints[2],
            rw::RGBA(0xFFu, 0xFFu, 0xFFu, 0xFFu));
        lpDisplay->DrawSolidTriangle(laDisplTriPoints[0], laDisplTriPoints[1], laDisplTriPoints[2], lColour);
    }

    // @ X360 0x828ABF48. Translate the three triangle corners by lViewOffset. A miss draws a
    // blue filled outline; a hit draws white and marks both contact points with the target's
    // three 0.1-unit axis ticks. DWARF declares every Vector3/MaskScalar parameter const and no
    // locals, so the offsets are argument expressions; ARTIST hoists the three vertex adds of both
    // arms above the branch (0x828ABF94..0x828ABFA8) and computes each contact sum once
    // (0x828ABFC8, 0x828AC10C).
    void SceneManagerDebugComponent::DrawTriangle(CgsDev::Debug3DImmediateRender* lpDisplay,
                                                    const Vector3 lViewOffset, const Vector3 lV0,
                                                    const Vector3 lV1, const Vector3 lV2,
                                                    const rw::math::vpu::MaskScalar lIntersect,
                                                    const Vector3 lSphereContact,
                                                    const Vector3 lTriangleContact)
    {
        if (lIntersect.GetBool())
        {
            lpDisplay->DrawQuad(lV0 + lViewOffset, lV0 + lViewOffset, lV1 + lViewOffset, lV2 + lViewOffset,
                                rw::RGBA(0xFFu, 0xFFu, 0xFFu, 0xFFu));

            // Six white 0.1-unit axis ticks (0.1f = 0x82004014; axes 0x82181500/10/20), sphere contact
            // first (0x828ABFC8 adds the offset after the quad), then the triangle contact (0x828AC10C).
            lpDisplay->DrawLine((lSphereContact + lViewOffset) - rw::math::vpu::GetVector3_XAxis() * 0.1f,   // 0.1f: 0x82004014
                                (lSphereContact + lViewOffset) + rw::math::vpu::GetVector3_XAxis() * 0.1f,   // 0.1f: 0x82004014
                                rw::RGBA(0xFFu, 0xFFu, 0xFFu, 0xFFu));
            lpDisplay->DrawLine((lSphereContact + lViewOffset) - rw::math::vpu::GetVector3_YAxis() * 0.1f,   // 0.1f: 0x82004014
                                (lSphereContact + lViewOffset) + rw::math::vpu::GetVector3_YAxis() * 0.1f,   // 0.1f: 0x82004014
                                rw::RGBA(0xFFu, 0xFFu, 0xFFu, 0xFFu));
            lpDisplay->DrawLine((lSphereContact + lViewOffset) - rw::math::vpu::GetVector3_ZAxis() * 0.1f,   // 0.1f: 0x82004014
                                (lSphereContact + lViewOffset) + rw::math::vpu::GetVector3_ZAxis() * 0.1f,   // 0.1f: 0x82004014
                                rw::RGBA(0xFFu, 0xFFu, 0xFFu, 0xFFu));

            lpDisplay->DrawLine((lTriangleContact + lViewOffset) - rw::math::vpu::GetVector3_XAxis() * 0.1f,   // 0.1f: 0x82004014
                                (lTriangleContact + lViewOffset) + rw::math::vpu::GetVector3_XAxis() * 0.1f,   // 0.1f: 0x82004014
                                rw::RGBA(0xFFu, 0xFFu, 0xFFu, 0xFFu));
            lpDisplay->DrawLine((lTriangleContact + lViewOffset) - rw::math::vpu::GetVector3_YAxis() * 0.1f,   // 0.1f: 0x82004014
                                (lTriangleContact + lViewOffset) + rw::math::vpu::GetVector3_YAxis() * 0.1f,   // 0.1f: 0x82004014
                                rw::RGBA(0xFFu, 0xFFu, 0xFFu, 0xFFu));
            lpDisplay->DrawLine((lTriangleContact + lViewOffset) - rw::math::vpu::GetVector3_ZAxis() * 0.1f,   // 0.1f: 0x82004014
                                (lTriangleContact + lViewOffset) + rw::math::vpu::GetVector3_ZAxis() * 0.1f,   // 0.1f: 0x82004014
                                rw::RGBA(0xFFu, 0xFFu, 0xFFu, 0xFFu));
        }
        else
        {
            // The ARTIST immediate is 0xFFFF0000 (0x828AC214 lis r4,-1); RGBA packs (a<<24)|(b<<16)|(g<<8)|r.
            lpDisplay->DrawQuad(lV0 + lViewOffset, lV0 + lViewOffset, lV1 + lViewOffset, lV2 + lViewOffset,
                                rw::RGBA(0x00u, 0x00u, 0xFFu, 0xFFu));
        }
    }

    // The scene-query statistics OnActivate binds: DWARF CgsSceneManagerModule.cpp:64..:75 (`extern int32_t`, namespace
    // scope), defined in CgsSceneManagerModule.cpp (.bss 0x83084860..0x8308488C).
    extern s32 siProcessFineQueriesLineFineCount;
    extern s32 siProcessFineQueriesLineNearCount;
    extern s32 siProcessFineQueriesLineFastDSCount;
    extern s32 siProcessFineQueriesSphereFastCount;
    extern s32 siProcessFineQueriesVolFineCount;
    extern s32 siProcessFineQueriesVolNearCount;
    extern s32 siProcessGeneratedTriCollisionLineTestsCount;
    extern s32 siProcessGeneratedTriCollisionLineTestNearestsCount;
    extern s32 siProcessTotalTriCollisionLineTestsCount;
    extern s32 siProcessTotalTriCollisionLineTestNearestsCount;
    extern s32 siProcessMaxSingleTriCollisionLineTestsCount;
    extern s32 siProcessMaxSingleTriCollisionLineTestNearestsCount;

    // @ X360 0x828AB568. Captions, registration order, ranges, increments and read-only state
    // are taken from the original ARTIST calls. The dirty flag and statistics remain their
    // original owner storage in SceneManagerModule/TriangleCacheManager.
    void SceneManagerDebugComponent::OnActivate()
    {
        RegisterVariable(&mbDrawCollisionVolumes, "Draw Collision Volumes");
        RegisterVariable(&mbDrawTriangleTest, "Draw Triangle Test");
        RegisterVariable(&mbDrawPadding, "Draw Padding");

        RegisterVariable(&mTriangleOffset.X(), "TriX");
        RegisterVariable(&mTriangleOffset.Y(), "TriY");
        RegisterVariable(&mTriangleOffset.Z(), "TriZ");
        RegisterVariable(&mfTriangleScale, "TriScale");
        RegisterVariable(&mfPadding, "Padding");
        SetStep(&mTriangleOffset.X(), 0.025f);
        SetStep(&mTriangleOffset.Y(), 0.025f);
        SetStep(&mTriangleOffset.Z(), 0.025f);
        SetStep(&mfTriangleScale, 0.25f);
        SetStep(&mfPadding, 0.25f);

        RegisterVariable(&mbDrawCachedTriangles, "Draw cached triangles");
        RegisterVariable(&mbDrawCacheSpheres, "Draw cache spheres");
        RegisterVariable(&mbDrawNonCachedTriangles, "Draw non-cached triangles");
        RegisterVariable(&mbDrawNonCachedSpheres, "Draw non-cached spheres");

        RegisterVariable(&miTestsToExecute, "Tests To Execute");
        SetRange(&miTestsToExecute, 1, 1000000);
        SetStep(&miTestsToExecute, 1000);
        RegisterVariable(&miTotalCycles, "Total Cycles");
        SetReadOnly(&miTotalCycles, true);
        RegisterVariable(&miCyclesPerCall, "Cycles Per Call");
        SetReadOnly(&miCyclesPerCall, true);
        RegisterVariable(&miCyclesPerTriangle, "Cycles Per Triangle");
        SetReadOnly(&miCyclesPerTriangle, true);

        bool* lpbForceCachesDirty =
            &const_cast<SceneManagerModule*>(mpSceneManagerModule)->mTriangleCacheManager.mbDEBUGForceAllDirty;
        RegisterVariable(lpbForceCachesDirty, "Force caches to be dirty");

        RegisterVariable(&siProcessFineQueriesLineFineCount, "Num fine LTs");
        RegisterVariable(&siProcessFineQueriesLineNearCount, "Num fine LTNs");
        RegisterVariable(&siProcessFineQueriesLineFastDSCount, "Num fine LTFDSs");
        RegisterVariable(&siProcessFineQueriesSphereFastCount, "Num fine STFs");
        RegisterVariable(&siProcessFineQueriesVolFineCount, "Num fine VTs");
        RegisterVariable(&siProcessFineQueriesVolNearCount, "Num fine VTNs");
        RegisterVariable(&siProcessGeneratedTriCollisionLineTestsCount, "Num generated Triangle LTs");
        RegisterVariable(&siProcessGeneratedTriCollisionLineTestNearestsCount, "Num generated Triangle LTNs");
        RegisterVariable(&siProcessTotalTriCollisionLineTestsCount, "Total triangle LTs");
        RegisterVariable(&siProcessTotalTriCollisionLineTestNearestsCount, "Total triangle LTNs");
        RegisterVariable(&siProcessMaxSingleTriCollisionLineTestsCount, "Max triangle LTs");
        RegisterVariable(&siProcessMaxSingleTriCollisionLineTestNearestsCount, "Max triangle LTNs");

        SetReadOnly(&siProcessFineQueriesLineFineCount, true);
        SetReadOnly(&siProcessFineQueriesLineNearCount, true);
        SetReadOnly(&siProcessFineQueriesLineFastDSCount, true);
        SetReadOnly(&siProcessFineQueriesSphereFastCount, true);
        SetReadOnly(&siProcessFineQueriesVolFineCount, true);
        SetReadOnly(&siProcessFineQueriesVolNearCount, true);
        SetReadOnly(&siProcessGeneratedTriCollisionLineTestsCount, true);
        SetReadOnly(&siProcessGeneratedTriCollisionLineTestNearestsCount, true);
        SetReadOnly(&siProcessTotalTriCollisionLineTestsCount, true);
        SetReadOnly(&siProcessTotalTriCollisionLineTestNearestsCount, true);
        SetReadOnly(&siProcessMaxSingleTriCollisionLineTestsCount, true);
        SetReadOnly(&siProcessMaxSingleTriCollisionLineTestNearestsCount, true);
    }

    // Every slot of the volume-instance pool; empty slots are skipped. Each instance's volume is
    // looked up by its volume index in the volume manager.
    void SceneManagerDebugComponent::DrawPrimitives(CgsDev::Debug3DImmediateRender* lpRender)
    {
        for (s32 liIndex = 0; liIndex < KI_MAX_NUM_VOLUME_INSTANCES; ++liIndex)
        {
            const VolumeInstance* lpVolumeInstance =
                mpSceneManagerModule->mEntityManager.GetVolumeInstance(liIndex);
            if (lpVolumeInstance == 0)
                continue;

            const rw::collision::Volume* lpVolume = mpSceneManagerModule->mVolumeManager.GetRwVolume(lpVolumeInstance->miVolumeIndex);
            DebugRenderCollisionVolume(lpVolume, lpRender, lpVolumeInstance->mWorldSpaceTransform);
        }
    }

    // DWARF CgsSceneManagerDebugComponent.cpp:554..:596. Box (:554 lHalfDimensions, :556 lCompleteTransform), capsule
    // (:563), sphere (:575 lfRadius, :577 lCompleteTransform), cylinder (:584), then the corrupted-type assert (:596);
    // ARTIST's jump table 0x828ABB64 sends types 1 (sphere) 0x828ABD9C, 2 (capsule) 0x828ABC78, 4 (box) 0x828ABB78,
    // 5 (cylinder) 0x828ABDF0, and 3 / 6 / 7 to the assert (0x828ABF14). Every case composes the volume's relative
    // transform with lTransform (operator*, ARTIST's inlined Mult) and draws in black (0xFF000000, lis r5,-0x100).
    void SceneManagerDebugComponent::DebugRenderCollisionVolume(const rw::collision::Volume* lpVolume,
                                                                CgsDev::Debug3DImmediateRender* lpDisplay,
                                                                const Matrix44Affine& lTransform) const
    {
        switch (lpVolume->GetType())
        {
            case rw::collision::VOLUMETYPEBOX:
            {
                Vector3 lHalfDimensions(lpVolume->mBoxData.mfHx, lpVolume->mBoxData.mfHy, lpVolume->mBoxData.mfHz);
                Matrix44Affine lCompleteTransform = *lpVolume->GetRelativeTransform() * lTransform;
                lpDisplay->DrawBox(-lHalfDimensions, lHalfDimensions, lCompleteTransform, rw::RGBA(0, 0, 0, 255));
            }
            break;

            case rw::collision::VOLUMETYPECAPSULE:
            {
                Matrix44Affine lCompleteTransform = *lpVolume->GetRelativeTransform() * lTransform;
                Vector3 lPoint1(0.0f, 0.0f, -lpVolume->mCapsuleData.mfHalfHeight);
                Vector3 lPoint2(0.0f, 0.0f, lpVolume->mCapsuleData.mfHalfHeight);
                lpDisplay->DrawCapsule(rw::math::vpu::TransformPoint(lPoint1, lCompleteTransform),
                                       rw::math::vpu::TransformPoint(lPoint2, lCompleteTransform),
                                       lpVolume->GetRadius(), rw::RGBA(0, 0, 0, 255));
            }
            break;

            case rw::collision::VOLUMETYPESPHERE:
            {
                const f32 lfRadius = lpVolume->GetRadius();
                Matrix44Affine lCompleteTransform = *lpVolume->GetRelativeTransform() * lTransform;
                lpDisplay->DrawHollowSphere(lCompleteTransform.wAxis, lfRadius, rw::RGBA(0, 0, 0, 255));
            }
            break;

            case rw::collision::VOLUMETYPECYLINDER:
            {
                Matrix44Affine lCompleteTransform = *lpVolume->GetRelativeTransform() * lTransform;
                Vector3 lPoint1(0.0f, 0.0f, -lpVolume->mCylinderData.mfHalfHeight);
                Vector3 lPoint2(0.0f, 0.0f, lpVolume->mCylinderData.mfHalfHeight);
                lpDisplay->DrawCylinder(rw::math::vpu::TransformPoint(lPoint1, lCompleteTransform),
                                        rw::math::vpu::TransformPoint(lPoint2, lCompleteTransform),
                                        lpVolume->GetRadius(), rw::RGBA(0, 0, 0, 255));
            }
            break;

            default:
                CGS_FAIL_AT("Collision volume very confused about what type it is... corrupted?", CGS_ARTIST_CGSSCENEMANAGERDEBUGCOMPONENT_FILE, 596);
                break;
        }
    }
}
