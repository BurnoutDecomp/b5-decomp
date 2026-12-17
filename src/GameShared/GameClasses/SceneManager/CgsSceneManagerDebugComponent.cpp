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
#include "rw/math/vpu/matrix44affine_operation.h"                                            // TransformPoint / operator*
#include "GameShared/GameClasses/System/Timer/CgsTimeUtils.h"

#include <vectorintrinsics.h>
#include <cmath>
#include <cstring>
#define CGS_ARTIST_CGSSCENEMANAGERDEBUGCOMPONENT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsSceneManagerDebugComponent.cpp"
// CgsSceneManager::SceneManagerDebugComponent -- GetName, DrawPrimitives and the collision-volume
// draw it drives.

namespace CgsSceneManager
{
    namespace
    {
        // ARTIST dword_82F33F60: Construct stores the Triangle-Sphere test monitor handle here.
        s32 siTriangleTestPerfMon = -1;

        // Stands in for DWARF Mask4::GetX/GetY/GetZ/GetW (DrawTriangleTest, the call list names Mask4::GetZ), which the tree's
        // mask4.h does not declare yet (header lead): the lane's bits splatted into a MaskScalar.
        rw::math::vpu::MaskScalar BroadcastMaskLane(const f32& lrLane)
        {
            u32 luMaskBits = 0;
            std::memcpy(&luMaskBits, &lrLane, sizeof(luMaskBits));

            rw::math::vpu::VectorIntrinsic lvLane;
            lvLane.u[0] = luMaskBits;
            return rw::math::vpu::MaskScalar(__vspltw(lvLane, 0));
        }

    }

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

    // @ X360 0x828C2E70. Test the four identical Triangle4 lanes against the fixed swept sphere,
    // time the requested number of kernel calls, then draw the sphere, optional padding sphere,
    // and each lane's triangle/contact pair in the target order.
    void SceneManagerDebugComponent::DrawTriangleTest(CgsDev::Debug3DImmediateRender* lpRender)
    {
        lpRender->SetZTestEnable(CgsDev::Debug3DImmediateRender::E_ZTEST_OFF);
        lpRender->SetZTestEnable(CgsDev::Debug3DImmediateRender::E_ZTEST_ON);
        lpRender->SetZTestEnable(CgsDev::Debug3DImmediateRender::E_ZTEST_OFF);
        lpRender->SetZTestEnable(CgsDev::Debug3DImmediateRender::E_ZTEST_ON);

        const Vector3Plus lSpherePositionAndRadius(0.5f, 1.0f, 0.5f, 0.5f);
        const Vector3Plus lSphereDirectionAndLength(0.0f, -1.0f, 0.0f, 1.0f);
        CgsGeometric::SweptSphere lSweptSphere;
        lSweptSphere.Set(lSpherePositionAndRadius, lSphereDirectionAndLength);

        const f32 lfTriX = static_cast<f32>(mTriangleOffset.GetX());
        const f32 lfTriY = static_cast<f32>(mTriangleOffset.GetY());
        const f32 lfTriZ = static_cast<f32>(mTriangleOffset.GetZ());
        const f32 lfTriScale = mfTriangleScale;
        const f32 lfTriXPlusScale = lfTriScale + lfTriX;
        const f32 lfTriZPlusScale = lfTriScale + lfTriZ;

        CgsGeometric::Triangle4 lTriangles;
        lTriangles.mVertex0X.Set(lfTriX, lfTriX, lfTriX, lfTriX);
        lTriangles.mVertex0Y.Set(lfTriY, lfTriY, lfTriY, lfTriY);
        lTriangles.mVertex0Z.Set(lfTriZ, lfTriZ, lfTriZ, lfTriZ);
        lTriangles.mVertex1X.Set(lfTriX, lfTriX, lfTriX, lfTriX);
        lTriangles.mVertex1Y.Set(lfTriY, lfTriY, lfTriY, lfTriY);
        lTriangles.mVertex1Z.Set(lfTriZPlusScale, lfTriZPlusScale, lfTriZPlusScale, lfTriZPlusScale);
        lTriangles.mVertex2X.Set(lfTriXPlusScale, lfTriXPlusScale, lfTriXPlusScale, lfTriXPlusScale);
        lTriangles.mVertex2Y.Set(lfTriY, lfTriY, lfTriY, lfTriY);
        lTriangles.mVertex2Z.Set(lfTriZ, lfTriZ, lfTriZ, lfTriZ);
        lTriangles.mValidMasks.mV = __vspltisw(-1);
        lTriangles.mSurfaceTags.SetZero();
        lTriangles.mEdge0Cosigns.SetZero();
        lTriangles.mEdge1Cosigns.SetZero();
        lTriangles.mEdge2Cosigns.SetZero();

        Vector3 laContactNormals[4];
        Vector3 laTriangleNormals[4];
        Vector3Plus laSphereContactPoints[4];
        Vector3Plus laTriangleContactPoints[4];
        CgsGeometric::Triangle4::Mask4 lIntersectMask;

        CgsDev::PerfMonCpu::StartMonitor(siTriangleTestPerfMon);
        const u64 luStartTime = CgsSystem::GetSystemTimerBaseTime();
        for (s32 liTest = 0; liTest < miTestsToExecute; ++liTest)
        {
            lIntersectMask = CgsGeometric::IntersectTriangle4SweptSphere(
                lSweptSphere, lTriangles,
                laContactNormals[0], laTriangleNormals[0], laSphereContactPoints[0], laTriangleContactPoints[0],
                laContactNormals[1], laTriangleNormals[1], laSphereContactPoints[1], laTriangleContactPoints[1],
                laContactNormals[2], laTriangleNormals[2], laSphereContactPoints[2], laTriangleContactPoints[2],
                laContactNormals[3], laTriangleNormals[3], laSphereContactPoints[3], laTriangleContactPoints[3]);
        }
        const u64 luElapsedTicks = CgsSystem::GetSystemTimerBaseTime() - luStartTime;
        const u64 luTimerFrequency = CgsSystem::GetSystemTimerFrequency();
        const u64 luElapsedScaled = luElapsedTicks * 3200000000ULL;
        const u64 luTotalCycles = luElapsedScaled / luTimerFrequency;
        miTotalCycles = static_cast<s32>(static_cast<u32>(luTotalCycles));
        miCyclesPerCall = miTotalCycles / miTestsToExecute;
        miCyclesPerTriangle = miCyclesPerCall / 4;
        CgsDev::PerfMonCpu::StopMonitor(siTriangleTestPerfMon);

        const Vector3 lSpherePosition = Vector3(lSpherePositionAndRadius.mV);
        const Vector3 lSphereWorldPosition(__vaddfp(lSpherePosition.mV, mInitialCameraPosition.mV));
        lpRender->DrawSphere(lSphereWorldPosition, static_cast<f32>(lSpherePositionAndRadius.GetPlus()),
            rw::RGBA(0xFFu, 0x00u, 0x00u, 0x64u)); // ARTIST r5 = 0x640000FF

        if (mbDrawPadding)
        {
            lpRender->DrawSphere(lSphereWorldPosition, mfPadding,
                rw::RGBA(0x00u, 0xFFu, 0xFFu, 0x63u)); // ARTIST r5 = 0x63FFFF00
        }

        Vector3 lTriangleVertex0(lfTriX, lfTriY, lfTriZ);
        lTriangleVertex0.mV.v[3] = lfTriX;
        Vector3 lTriangleVertex1(lfTriX, lfTriY, lfTriZPlusScale);
        lTriangleVertex1.mV.v[3] = lfTriX;
        Vector3 lTriangleVertex2(lfTriXPlusScale, lfTriY, lfTriZ);
        lTriangleVertex2.mV.v[3] = lfTriXPlusScale;

        DrawTriangle(lpRender, mInitialCameraPosition, lTriangleVertex0, lTriangleVertex1, lTriangleVertex2,
            BroadcastMaskLane(lIntersectMask.mV.v[0]),
            Vector3(laSphereContactPoints[0].mV), Vector3(laTriangleContactPoints[0].mV));
        DrawTriangle(lpRender, mInitialCameraPosition, lTriangleVertex0, lTriangleVertex1, lTriangleVertex2,
            BroadcastMaskLane(lIntersectMask.mV.v[1]),
            Vector3(laSphereContactPoints[1].mV), Vector3(laTriangleContactPoints[1].mV));
        DrawTriangle(lpRender, mInitialCameraPosition, lTriangleVertex0, lTriangleVertex1, lTriangleVertex2,
            BroadcastMaskLane(lIntersectMask.mV.v[2]),
            Vector3(laSphereContactPoints[2].mV), Vector3(laTriangleContactPoints[2].mV));
        DrawTriangle(lpRender, mInitialCameraPosition, lTriangleVertex0, lTriangleVertex1, lTriangleVertex2,
            BroadcastMaskLane(lIntersectMask.mV.v[3]),
            Vector3(laSphereContactPoints[3].mV), Vector3(laTriangleContactPoints[3].mV));
    }

    // @ X360 0x828C2560. Walk each used cache slot and its cached Triangle4 batches, drawing
    // only lanes whose validity mask is nonzero. GetTrianglesForCachedObject retains the target
    // cache-allocation assert, including for a used slot with no cached batches.
    void SceneManagerDebugComponent::DrawCachedObjectTriangles(CgsDev::Debug3DImmediateRender* lpRender)
    {
        const TriangleCacheManager& lrCache = mpSceneManagerModule->mTriangleCacheManager;
        const rw::RGBA lColour(0x00u, 0x00u, 0xFFu, 0x80u); // ARTIST dword_82F33FC0 = 0x80FF0000

        for (s32 liSlot = 0; liSlot < static_cast<s32>(KU_MAX_CACHED_OBJECTS); ++liSlot)
        {
            if (!lrCache.mUsedCacheSlots.IsBitSet(static_cast<u32>(liSlot)))
                continue;

            const CacheSlot& lrSlot = lrCache.mpaCachedObjectSlots[liSlot];
            const CgsGeometric::Triangle4* lpaBatches = lrCache.GetTrianglesForCachedObject(liSlot);
            for (s32 liBatch = 0; liBatch < lrSlot.miNumCachedTriangleBatches; ++liBatch)
            {
                const CgsGeometric::Triangle4& lrBatch = lpaBatches[liBatch];
                for (s32 liLane = 0; liLane < 4; ++liLane)
                {
                    if (lrBatch.mValidMasks.mV.v[liLane] == 0.0f)
                        continue;

                    // ARTIST builds each world-space point as {x, y, z, 1}; retain that
                    // homogeneous lane when gathering the three SoA coordinates.
                    Vector3 lvVertex0(
                        lrBatch.mVertex0X.mV.v[liLane],
                        lrBatch.mVertex0Y.mV.v[liLane],
                        lrBatch.mVertex0Z.mV.v[liLane]);
                    lvVertex0.mV.v[3] = 1.0f;
                    Vector3 lvVertex1(
                        lrBatch.mVertex1X.mV.v[liLane],
                        lrBatch.mVertex1Y.mV.v[liLane],
                        lrBatch.mVertex1Z.mV.v[liLane]);
                    lvVertex1.mV.v[3] = 1.0f;
                    Vector3 lvVertex2(
                        lrBatch.mVertex2X.mV.v[liLane],
                        lrBatch.mVertex2Y.mV.v[liLane],
                        lrBatch.mVertex2Z.mV.v[liLane]);
                    lvVertex2.mV.v[3] = 1.0f;
                    DrawCachedTriangle(lpRender, lvVertex0, lvVertex1, lvVertex2, lColour);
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
