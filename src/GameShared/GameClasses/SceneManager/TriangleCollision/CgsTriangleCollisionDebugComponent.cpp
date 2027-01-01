#include "GameShared/GameClasses/SceneManager/TriangleCollision/CgsTriangleCollisionDebugComponent.h"
#include <new>   // operator new[]: BuildSpacialMap's new char[] calls it (ARTIST 0x828AAD8C -> 0x82C08C00)
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox4.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsBox.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsSweptSphere.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"
#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoup.h"
#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoupList.h"
#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoupSpacialNode.h"
#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoupPoly.h"
#include "GameShared/GameClasses/Geometric/Intersection/CgsIntersectionPerfMon.h"
#include "GameShared/GameClasses/Geometric/Intersection/CgsPolygonSoupTests.h"
#include "GameShared/GameClasses/Geometric/Intersection/CgsTriangleBox.h"
#include "GameShared/GameClasses/Geometric/Intersection/CgsTriangleSphere.h"
#include "GameShared/GameClasses/SceneManager/TriangleCollision/CgsTriangleCollisionManager.h"
#include "GameShared/GameClasses/System/Timer/CgsTimeUtils.h"
#include "GameShared/GameClasses/Containers/CgsBitArray.h"
#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"   // TestAxisAlignedBoxAxisAlignedBox
#include "rw/math/fpu/scalar_operation.h"
#include "rw/math/fpu/vector3_operation.h"
#include "rw/math/vpu/matrix44_operation.h"
#include "rw/math/vpu/matrix44affine_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/trig.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/matrix44_operation_platform_inline.h"

#define CGS_ARTIST_CGSTRIANGLECOLLISIONDEBUGCOMPONENT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\TriangleCollision/CgsTriangleCollisionDebugComponent.cpp"
namespace CgsSceneManager
{
    // DWARF CgsTriangleCollisionDebugComponent.cpp:36.
    const u8 KU_COLLISION_ALPHA = 96;

    // DWARF CgsTriangleCollisionDebugComponent.cpp:39, ARTIST 0x82F33F80 (.data): one colour per soup, modulo sixteen.
    rw::RGBA kauZoneColours[16] =
    {
        rw::RGBA(255, 128, 128, KU_COLLISION_ALPHA), rw::RGBA(255, 255,   0, KU_COLLISION_ALPHA),
        rw::RGBA(128, 255, 128, KU_COLLISION_ALPHA), rw::RGBA(  0,   0, 255, KU_COLLISION_ALPHA),
        rw::RGBA(128,   0,  64, KU_COLLISION_ALPHA), rw::RGBA( 64, 128, 128, KU_COLLISION_ALPHA),
        rw::RGBA(  0, 255, 255, KU_COLLISION_ALPHA), rw::RGBA(255, 128,   0, KU_COLLISION_ALPHA),
        rw::RGBA(128,   0, 255, KU_COLLISION_ALPHA), rw::RGBA(192, 192, 192, KU_COLLISION_ALPHA),
        rw::RGBA(  0, 128,   0, KU_COLLISION_ALPHA), rw::RGBA(255,   0,   0, KU_COLLISION_ALPHA),
        rw::RGBA( 64,   0, 128, KU_COLLISION_ALPHA), rw::RGBA(  0,   0,   0, KU_COLLISION_ALPHA),
        rw::RGBA(255, 255, 255, KU_COLLISION_ALPHA), rw::RGBA(  0, 128, 192, KU_COLLISION_ALPHA)
    };

    DrawCollisionPolyCallbackData
        TriangleCollisionDebugComponent::saDrawPolyCallbacks[KI_MAX_NUM_COLLISION_POLY_CALLBACKS];   // no start-up initializer in ARTIST
    s32 TriangleCollisionDebugComponent::siNumDrawPolyCallbacks = 0;

    void DrawCollisionPolyCallbackData::Construct(DrawCollisionPolyCallback* lpfCallback,
                                                  void* lpUserData)
    {
        CGS_ASSERT_AT(lpfCallback != NULL,
                   "lpCallbackFunc != NULL",
                                         "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\trianglecollision\\CgsTriangleCollisionDebugComponent.h", 323);
        mpCallbackFunc = lpfCallback;
        mpUserData = lpUserData;
    }

    DrawCollisionPolyCallbackData::DrawCollisionPolyCallback*
    DrawCollisionPolyCallbackData::GetCallback()
    {
        return mpCallbackFunc;
    }

    void* DrawCollisionPolyCallbackData::GetUserData()
    {
        return mpUserData;
    }

    // ARTIST 0x828AAF18. A full four-entry registry returns false; otherwise the current
    // count selects a slot and is incremented before its callback/user-data pair is stored.
    bool TriangleCollisionDebugComponent::RegisterDrawCollisionPolyCallback(
        DrawCollisionPolyCallbackData::DrawCollisionPolyCallback* lpfCallback,
        void* lpUserData)
    {
        CGS_ASSERT_AT(lpfCallback != NULL,
                   "lpHandlerFunc != NULL",
                                         "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\TriangleCollision/CgsTriangleCollisionDebugComponent.cpp", 1472);
        if (siNumDrawPolyCallbacks < KI_MAX_NUM_COLLISION_POLY_CALLBACKS)
        {
            ++siNumDrawPolyCallbacks;
            DrawCollisionPolyCallbackData& lrSlot =
                GetDrawCollisionPolyCallback(siNumDrawPolyCallbacks - 1);
            lrSlot.Construct(lpfCallback, lpUserData);
            return true;
        }
        return false;
    }

    // ARTIST 0x828B3340. The statements follow the PS3 line table's source order
    // (CgsTriangleCollisionDebugComponent.cpp:95..:139 for the stores, :141..:146 for the six CPU monitors,
    // :148 the empty registration call); the PS3 body's offsets equal the X360's. The X360 does not store
    // mbDrawPolyNormals in this body (no store to +0x72 in either build).
    void TriangleCollisionDebugComponent::Construct(
        const TriangleCollisionManager* lpTriCollisionManager)
    {
        CGS_ASSERT_AT(lpTriCollisionManager != 0, "lpTriCollisionManager != NULL", CGS_ARTIST_CGSTRIANGLECOLLISIONDEBUGCOMPONENT_FILE, 90);
        CgsDev::DebugComponent::Construct();   // ARTIST 0x828B338C: the base's empty body, folded at 0x8284CB38
        mpTriCollisionManager = lpTriCollisionManager;

        mbDrawPolySoups = false;
        mbDrawSoupAabbs = false;
        mbUpdateViewFrustum = true;
        mbTestSphere = false;
        mbNeedToInitSpherePos = true;
        mbDrawEdgeCosines = false;

        mbTestLine = false;
        mbNeedToInitLinePosition = false;
        mpcSpacialBuffer = 0;

        mfSoupDrawDistance = 27.5f;   // 0x820F4754
        mSpherePos.SetZero();
        mfSphereRad = 0.5f;           // 0x820F2708

        muSphereTestCycles = 0;
        mfSphereTestTimeSecs = 0.0f;
        mfSphereTestTimePercentFrame = 0.0f;
        miSphereTestResultCount = 0;
        miMaxLevelToDraw = KI_MAX_NUM_LEVELS;
        miMinLevelToDraw = 0;
        miNumLevels = 1;
        miMemUse = 0;
        miLastNumLevels = 0;

        mbTestBox = false;
        mbNeedToInitBoxPos = true;
        mBoxPos.SetZero();
        mBoxSize.Set(1.0f, 1.0f, 1.0f);   // 0x82001C98
        mBoxOrientation.SetZero();
        muBoxTestCycles = 0;
        miNumBoxTests = 0;
        muBoxTestCyclesPerTriangle = 0;
        mfBoxTestTime = 0.0f;
        mfBoxTestPercent = 0.0f;

        mbTestSweptSphere = false;
        mbNeedToInitSweptSpherePos = true;
        mSweptSpherePos.SetZero();
        mSweptSphereSize = 1.0f;          // 0x82001C98
        mSweptSphereVelocity.SetZero();

        // The 10.0f budget of every monitor is the literal at 0x82004A20 (loaded once, 0x828B348C).
        miSphereTestPerfMon = CgsDev::PerfMonCpu::AddMonitor(
            "Sphere test perf mon", CgsDev::E_PMP_4, false, 10.0f /* 0x82004A20 */, true);
        miSphereTestGetListsPerfMon = CgsDev::PerfMonCpu::AddMonitor(
            "  ST: Get lists", CgsDev::E_PMP_4, false, 10.0f /* 0x82004A20 */, true);
        miSphereTestProcessSoupsPerfMon = CgsDev::PerfMonCpu::AddMonitor(
            "  ST: Process soups", CgsDev::E_PMP_4, false, 10.0f /* 0x82004A20 */, true);
        miLineTestPerfMon = CgsDev::PerfMonCpu::AddMonitor(
            "Line test perf mon", CgsDev::E_PMP_4, false, 10.0f /* 0x82004A20 */, true);
        miLineTestGetListsPerfMon = CgsDev::PerfMonCpu::AddMonitor(
            "  LT: Get lists", CgsDev::E_PMP_4, false, 10.0f /* 0x82004A20 */, true);
        miLineTestProcessSoupsPerfMon = CgsDev::PerfMonCpu::AddMonitor(
            "  LT: Process soups", CgsDev::E_PMP_4, false, 10.0f /* 0x82004A20 */, true);
        CgsGeometric::PolygonSoupTestPerformance::RegisterPerformanceMonitors();   // ARTIST 0x828B355C (empty, folded 0x8284CB38)
    }

    // ARTIST 0x828CAE88. Preserve the per-frame order: update the current frustum,
    // draw the previous spatial map, rebuild it if the level count changed, then run
    // each enabled collision query. The swept-sphere pass receives a null 2D renderer
    // exactly as the X360 caller's r5=0 argument does.
    void TriangleCollisionDebugComponent::RenderWorld(
        CgsDev::Debug3DImmediateRender* lpRenderer)
    {
        if (mbUpdateViewFrustum)
            UpdateViewFrustum(lpRenderer);

        if (mbDrawPolySoups)
            DrawPolySoups(lpRenderer);

        BuildSpacialMap();

        if (mbTestSphere)
            TestPolySoupSphereCollision(lpRenderer);

        if (mbTestBox)
            TestPolySoupBoxCollision(lpRenderer);

        if (mbTestSweptSphere)
            TestPolySoupSweptSphereCollision(lpRenderer, 0);
    }

    // ARTIST 0x828BF8C0. The world pass supplies a null 2D renderer; this
    // separate HUD route supplies the live renderer for swept-sphere text.
    void TriangleCollisionDebugComponent::RenderHUD(
        CgsDev::Debug2DImmediateRender* lpRenderer)
    {
        if (mbTestSweptSphere)
            TestPolySoupSweptSphereCollision(0, lpRenderer);
    }

    // ARTIST 0x828C0E20 (DWARF :1353). The six planes come from the columns of the view-projection matrix; each block builds one plane in the
    // shared normal and distance and stores it (RenderWare order: near, far, left, right, top, bottom).
    void TriangleCollisionDebugComponent::UpdateViewFrustum(
        CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        CGS_ASSERT_AT(lpDisplay != 0, "lpDisplay != NULL", CGS_ARTIST_CGSTRIANGLECOLLISIONDEBUGCOMPONENT_FILE, 1355);

        rw::math::vpu::Vector3 lNormal(0.0f, 0.0f, 0.0f);   // 0x82001CC0
        f32 lrDistance;

        const rw::math::vpu::Matrix44 lViewProj = lpDisplay->GetViewProjectionMatrix();

        {
            rw::collision::Plane lLeftPlane;
            lNormal.SetX(lViewProj.GetElem(0, 3) + lViewProj.GetElem(0, 0));
            lNormal.SetY(lViewProj.GetElem(1, 3) + lViewProj.GetElem(1, 0));
            lNormal.SetZ(lViewProj.GetElem(2, 3) + lViewProj.GetElem(2, 0));
            lrDistance = lViewProj.GetElem(3, 3) + lViewProj.GetElem(3, 0);
            lLeftPlane.SetNormal(lNormal);
            lLeftPlane.SetDistance(lrDistance);
            mViewFrustum.SetPlane(2, lLeftPlane);
        }
        {
            rw::collision::Plane lRightPlane;
            lNormal.SetX(lViewProj.GetElem(0, 3) - lViewProj.GetElem(0, 0));
            lNormal.SetY(lViewProj.GetElem(1, 3) - lViewProj.GetElem(1, 0));
            lNormal.SetZ(lViewProj.GetElem(2, 3) - lViewProj.GetElem(2, 0));
            lrDistance = lViewProj.GetElem(3, 3) - lViewProj.GetElem(3, 0);
            lRightPlane.SetNormal(lNormal);
            lRightPlane.SetDistance(lrDistance);
            mViewFrustum.SetPlane(3, lRightPlane);
        }
        {
            rw::collision::Plane lBottomPlane;
            lNormal.SetX(lViewProj.GetElem(0, 3) + lViewProj.GetElem(0, 1));
            lNormal.SetY(lViewProj.GetElem(1, 3) + lViewProj.GetElem(1, 1));
            lNormal.SetZ(lViewProj.GetElem(2, 3) + lViewProj.GetElem(2, 1));
            lrDistance = lViewProj.GetElem(3, 3) + lViewProj.GetElem(3, 1);
            lBottomPlane.SetNormal(lNormal);
            lBottomPlane.SetDistance(lrDistance);
            mViewFrustum.SetPlane(5, lBottomPlane);
        }
        {
            rw::collision::Plane lTopPlane;
            lNormal.SetX(lViewProj.GetElem(0, 3) - lViewProj.GetElem(0, 1));
            lNormal.SetY(lViewProj.GetElem(1, 3) - lViewProj.GetElem(1, 1));
            lNormal.SetZ(lViewProj.GetElem(2, 3) - lViewProj.GetElem(2, 1));
            lrDistance = lViewProj.GetElem(3, 3) - lViewProj.GetElem(3, 1);
            lTopPlane.SetNormal(lNormal);
            lTopPlane.SetDistance(lrDistance);
            mViewFrustum.SetPlane(4, lTopPlane);
        }
        {
            rw::collision::Plane lNearPlane;
            lNormal.SetX(lViewProj.GetElem(0, 2));
            lNormal.SetY(lViewProj.GetElem(1, 2));
            lNormal.SetZ(lViewProj.GetElem(2, 2));
            lrDistance = lViewProj.GetElem(3, 2);
            lNearPlane.SetNormal(lNormal);
            lNearPlane.SetDistance(lrDistance);
            mViewFrustum.SetPlane(0, lNearPlane);
        }
        {
            rw::collision::Plane lFarPlane;
            lNormal.SetX(lViewProj.GetElem(0, 3) - lViewProj.GetElem(0, 2));
            lNormal.SetY(lViewProj.GetElem(1, 3) - lViewProj.GetElem(1, 2));
            lNormal.SetZ(lViewProj.GetElem(2, 3) - lViewProj.GetElem(2, 2));
            lrDistance = lViewProj.GetElem(3, 3) - lViewProj.GetElem(3, 2);
            lFarPlane.SetNormal(lNormal);
            lFarPlane.SetDistance(lrDistance);
            mViewFrustum.SetPlane(1, lFarPlane);
        }
    }

    // ARTIST 0x828C09D8 (DWARF :1025). Draws the soups of every list whose box holds the camera: a soup is drawn when its own box holds the
    // camera or when its centre is nearer than a hundred metres.
    void TriangleCollisionDebugComponent::DrawPolySoups(
        CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        typedef CgsContainers::BitArray<16u> RenderedSoupBitArray;   // DWARF :70

        CGS_ASSERT_AT(lpDisplay != 0, "lpDisplay != NULL", CGS_ARTIST_CGSTRIANGLECOLLISIONDEBUGCOMPONENT_FILE, 1029);

        RenderedSoupBitArray lRenderedSoupBitArray;
        lRenderedSoupBitArray.Construct();
        lRenderedSoupBitArray.UnSetAll();

        for (s32 liSoupList = 0; liSoupList < mpTriCollisionManager->GetNumPolySoupLists(); ++liSoupList)
        {
            CgsGeometric::AxisAlignedBox lSoupListAabb;
            rw::math::vpu::Vector3 lCameraPos;
            const CgsGeometric::PolygonSoupList* lpPolySoupList = mpTriCollisionManager->GetPolySoupList(liSoupList);
            lSoupListAabb = lpPolySoupList->GetBoundingBox();
            lCameraPos = lpDisplay->GetCameraPosition();

            if (lSoupListAabb.ContainsPoint(lCameraPos))
            {
                for (s32 liSoup = 0; liSoup < lpPolySoupList->GetNumPolygonSoups(); ++liSoup)
                {
                    CgsGeometric::AxisAlignedBox lSoupAabb;
                    f32 lfSqDistToBox;
                    s32 liSoupMod = liSoup % 16;
                    const CgsGeometric::PolygonSoup* lpPolySoup = lpPolySoupList->GetPolygonSoup(liSoup);

                    lSoupAabb = lpPolySoupList->GetAxisAlignedBox(liSoup);
                    lfSqDistToBox = rw::math::vpu::MagnitudeSquared(lCameraPos - lSoupAabb.GetCentrePos());

                    const f32 kfSoupDrawDist = 100.0f;   // ARTIST folds its square, 10000.0f at 0x82005D9C
                    if (lSoupAabb.ContainsPoint(lCameraPos) || lfSqDistToBox < kfSoupDrawDist * kfSoupDrawDist)
                    {
                        lRenderedSoupBitArray.SetBit(liSoupMod);

                        for (u8 lu8Poly = 0; lu8Poly < lpPolySoup->GetNumPolygons(); ++lu8Poly)
                        {
                            DrawPolySoupPoly(lpDisplay, lpPolySoup, liSoup, lu8Poly, true);
                        }

                        if (mbDrawSoupAabbs)
                        {
                            rw::RGBA lBoxColour = kauZoneColours[liSoupMod];
                            lBoxColour.SetAlpha(255);
                            lpDisplay->DrawBox(lSoupAabb.GetMin(), lSoupAabb.GetMax(), lBoxColour);
                        }
                    }
                }
            }
        }
    }

    // ARTIST 0x828B3B98 (DWARF :1132). Draws one polygon through the registered callbacks when it faces into the view frustum and is near
    // enough, then, on request, the stored edge cosines: the face normal turned about each edge by the angle of its cosine.
    void TriangleCollisionDebugComponent::DrawPolySoupPoly(
        CgsDev::Debug3DImmediateRender* lpDisplay,
        const CgsGeometric::PolygonSoup* lpPolySoup,
        s32 liSoup,
        u8 lu8Poly,
        bool lbCullPolys)
    {
        CGS_ASSERT_AT(lpDisplay != 0, "lpDisplay != NULL", CGS_ARTIST_CGSTRIANGLECOLLISIONDEBUGCOMPONENT_FILE, 1136);

        bool lbIsQuad;
        bool lbIsPolyVisible;
        f32 lfSqDistToPoly;
        rw::math::vpu::Vector3 laPolyPoints[4];
        rw::math::vpu::Vector3 lPolyNormal;
        rw::math::vpu::Vector3 lAvgPoint;

        laPolyPoints[0].SetZero();
        laPolyPoints[1].SetZero();
        laPolyPoints[2].SetZero();
        laPolyPoints[3].SetZero();

        lbIsQuad = lu8Poly < lpPolySoup->GetNumQuads();

        const CgsGeometric::PolygonSoupPoly* lpPoly =
            reinterpret_cast<const CgsGeometric::PolygonSoupPoly*>(lpPolySoup->GetPolygon(lu8Poly));

        laPolyPoints[0] = lpPolySoup->GetVertexPosition(lpPoly->GetVertexIndex(0));
        laPolyPoints[1] = lpPolySoup->GetVertexPosition(lpPoly->GetVertexIndex(1));
        laPolyPoints[2] = lpPolySoup->GetVertexPosition(lpPoly->GetVertexIndex(2));

        lPolyNormal = rw::math::vpu::Normalize(rw::math::vpu::Cross(laPolyPoints[1] - laPolyPoints[0], laPolyPoints[2] - laPolyPoints[0]));

        if (lbIsQuad)
        {
            laPolyPoints[3] = lpPolySoup->GetVertexPosition(lpPoly->GetVertexIndex(3));
            lAvgPoint = (laPolyPoints[0] + laPolyPoints[1] + laPolyPoints[2] + laPolyPoints[3]) / 4.0f;   // 0x82004EF4
            lfSqDistToPoly = rw::math::vpu::MagnitudeSquared(lpDisplay->GetCameraPosition() - lAvgPoint);
            lbIsPolyVisible = IsPolyVisible(laPolyPoints, 4, lpDisplay);

            if (lbIsPolyVisible && (!lbCullPolys || lfSqDistToPoly < mfSoupDrawDistance * mfSoupDrawDistance))
            {
                DrawCollisionPoly(lpDisplay, laPolyPoints, 4, lPolyNormal, lpPoly->GetCollisionTag(), liSoup);
            }
        }
        else
        {
            lAvgPoint = (laPolyPoints[0] + laPolyPoints[1] + laPolyPoints[2]) / 3.0f;   // 0x82004270
            lfSqDistToPoly = rw::math::vpu::MagnitudeSquared(lpDisplay->GetCameraPosition() - lAvgPoint);
            lbIsPolyVisible = IsPolyVisible(laPolyPoints, 3, lpDisplay);

            if (lbIsPolyVisible && (!lbCullPolys || lfSqDistToPoly < mfSoupDrawDistance * mfSoupDrawDistance))
            {
                DrawCollisionPoly(lpDisplay, laPolyPoints, 3, lPolyNormal, lpPoly->GetCollisionTag(), liSoup);
            }
        }

        if (mbDrawEdgeCosines)
        {
            if (lbIsQuad)
            {
                for (s32 liEdge = 0; liEdge < 4; ++liEdge)
                {
                    rw::math::vpu::Vector3 lPointA;
                    rw::math::vpu::Vector3 lPointB;
                    rw::RGBA lCol;
                    switch (liEdge)
                    {
                    case 0:
                    default:
                        lPointA = laPolyPoints[0];
                        lPointB = laPolyPoints[1];
                        lCol = rw::RGBA(255, 255, 255, 255);
                        break;
                    case 1:
                        lPointA = laPolyPoints[1];
                        lPointB = laPolyPoints[3];
                        lCol = rw::RGBA(0, 255, 0, 255);
                        break;
                    case 2:
                        lPointA = laPolyPoints[2];
                        lPointB = laPolyPoints[0];
                        lCol = rw::RGBA(0, 0, 255, 255);
                        break;
                    case 3:
                        lPointA = laPolyPoints[3];
                        lPointB = laPolyPoints[2];
                        lCol = rw::RGBA(0, 0, 0, 255);
                        break;
                    }

                    f32 lfEdgeCos = lpPoly->GetEdgeCosineUncompressed(liEdge);

                    rw::math::vpu::Vector3 lEdgeCentre = (lPointA + lPointB) / rw::math::vpu::GetVecFloat_Two();
                    rw::math::vpu::Vector3 lAxis = rw::math::vpu::Normalize(lPointB - lPointA);
                    rw::math::vpu::Matrix44 lTrans = rw::math::vpu::Matrix44FromAxisRotationAngle(lAxis, rw::math::vpu::ACos(lfEdgeCos));
                    rw::math::vpu::Vector3 lRenderEdgeCos = rw::math::vpu::TransformVector(lPolyNormal, lTrans);
                    lpDisplay->DrawLine(lEdgeCentre, lEdgeCentre + lRenderEdgeCos, lCol);
                }
            }
            else
            {
                for (s32 liEdge = 0; liEdge < 3; ++liEdge)
                {
                    f32 lfEdgeCos = lpPoly->GetEdgeCosineUncompressed(liEdge);

                    rw::math::vpu::Vector3 lPointA = laPolyPoints[liEdge];
                    rw::math::vpu::Vector3 lPointB = laPolyPoints[(liEdge + 1) % 3];
                    rw::math::vpu::Vector3 lEdgeCentre = (lPointA + lPointB) / rw::math::vpu::GetVecFloat_Two();
                    rw::math::vpu::Vector3 lAxis = rw::math::vpu::Normalize(lPointB - lPointA);
                    rw::math::vpu::Matrix44 lTrans = rw::math::vpu::Matrix44FromAxisRotationAngle(lAxis, rw::math::vpu::ACos(lfEdgeCos));
                    rw::math::vpu::Vector3 lRenderEdgeCos = rw::math::vpu::TransformVector(lPolyNormal, lTrans);
                    lpDisplay->DrawLine(lEdgeCentre, lEdgeCentre + lRenderEdgeCos, rw::RGBA(255, 0, 0, 255));
                }
            }
        }
    }

    // ARTIST 0x828BF8E0 (DWARF :519). Draws the test sphere, the contacts of every triangle near it and those triangles, lifted off the
    // surface by two centimetres. The triangles are extracted with a five metre sphere.
    void TriangleCollisionDebugComponent::TestPolySoupSphereCollision(
        CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        if (mbNeedToInitSpherePos)
        {
            mSpherePos = rw::math::fpu::Vector3Template<f32>(lpDisplay->GetCameraPosition());
            mbNeedToInitSpherePos = false;
            mSpherePos.Z() += 10.0f;   // 0x82004A20
        }

        CgsGeometric::Sphere lSphere;
        lSphere.SetPosition(rw::math::vpu::Vector3(mSpherePos));
        lSphere.SetRadius(mfSphereRad);
        CgsGeometric::Triangle4 laTris[1024];

        lpDisplay->DrawSphere(lSphere.GetPosition(), lSphere.GetRadius(), rw::RGBA(255, 255, 255, 255));

        for (s32 liSoupList = 0; liSoupList < mpTriCollisionManager->GetNumPolySoupLists(); ++liSoupList)
        {
            CgsGeometric::AxisAlignedBox lSoupListAabb;
            s32 liSoup;
            const CgsGeometric::PolygonSoupList* lpPolySoupList = mpTriCollisionManager->GetPolySoupList(liSoupList);
            lSoupListAabb = lpPolySoupList->GetBoundingBox();

            if (lSoupListAabb.ContainsPoint(lSphere.GetPosition()))
            {
                for (liSoup = 0; liSoup < lpPolySoupList->GetNumPolygonSoups(); ++liSoup)
                {
                    const CgsGeometric::PolygonSoup* lpPolySoup = lpPolySoupList->GetPolygonSoup(liSoup);
                    lSphere.SetRadius(5.0f);   // 0x820F2718
                    s32 liNumTris = CgsGeometric::ExtractTriangle4ListIntersectingSphere(*lpPolySoup, lSphere, laTris, 1024, 0);
                    lSphere.SetRadius(mfSphereRad);

                    for (s32 liTri4Loop = 0; liTri4Loop < liNumTris; ++liTri4Loop)
                    {
                        rw::math::vpu::Vector3 laTriNormals[4];
                        rw::math::vpu::Vector3 laSphereNormals[4];
                        rw::math::vpu::Vector3Plus laTriPos[4];
                        rw::math::vpu::Vector3Plus laSpherePos[4];
                        rw::math::vpu::Mask4 lMask = CgsGeometric::IntersectTriangle4Sphere_HackyBurnoutVersion(
                            lSphere, laTris[liTri4Loop], rw::math::vpu::GetVecFloat_One(),
                            laSphereNormals[0], laTriNormals[0], laSpherePos[0], laTriPos[0],
                            laSphereNormals[1], laTriNormals[1], laSpherePos[1], laTriPos[1],
                            laSphereNormals[2], laTriNormals[2], laSpherePos[2], laTriPos[2],
                            laSphereNormals[3], laTriNormals[3], laSpherePos[3], laTriPos[3]);

                        for (s32 liResLoop = 0; liResLoop < 4; ++liResLoop)
                        {
                            bool lbResult = false;
                            if ((liResLoop == 0 && lMask.GetX().GetBool()) || (liResLoop == 1 && lMask.GetY().GetBool())
                                || (liResLoop == 2 && lMask.GetZ().GetBool()) || (liResLoop == 3 && lMask.GetW().GetBool()))
                            {
                                lbResult = true;
                            }

                            if (lbResult)
                            {
                                lpDisplay->DrawLine(laTriPos[liResLoop].GetVector3(), laSpherePos[liResLoop].GetVector3(), rw::RGBA(255, 0, 0, 255));
                            }
                        }

                        for (s32 liResLoop = 0; liResLoop < 4; ++liResLoop)
                        {
                            bool lbResult = false;
                            if ((liResLoop == 0 && laTris[liTri4Loop].mValidMasks.GetX().GetBool()) || (liResLoop == 1 && laTris[liTri4Loop].mValidMasks.GetY().GetBool())
                                || (liResLoop == 2 && laTris[liTri4Loop].mValidMasks.GetZ().GetBool()) || (liResLoop == 3 && laTris[liTri4Loop].mValidMasks.GetW().GetBool()))
                            {
                                lbResult = true;
                            }

                            if (lbResult)
                            {
                                CgsGeometric::Triangle4::AOSTriangle lTri;
                                laTris[liTri4Loop].GetAOSTriangle(liResLoop, &lTri);
                                lpDisplay->DrawSolidTriangle(lTri.mVertex0 + lTri.mNormal * 0.02f, lTri.mVertex1 + lTri.mNormal * 0.02f,   // 0.02f 0x82005574
                                                             lTri.mVertex2 + lTri.mNormal * 0.02f, rw::RGBA(255, 255, 255, 100));   // 0x82005574
                            }
                        }
                    }
                }
            }
        }
    }

    // ARTIST 0x828BFE80 (DWARF :755). Draws the test box, gathers the triangles near it and draws the contacts of each one; the time of the
    // intersection tests goes into the component's read-outs. The query radius is five times the largest side.
    void TriangleCollisionDebugComponent::TestPolySoupBoxCollision(
        CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        if (mbNeedToInitBoxPos)
        {
            mBoxPos = rw::math::fpu::Vector3Template<f32>(lpDisplay->GetCameraPosition());
            mbNeedToInitBoxPos = false;
            mBoxPos.Z() += 10.0f;   // 0x82004A20
        }

        rw::math::vpu::Matrix44Affine lTransform = rw::math::vpu::Matrix44AffineFromEulerXYZ(rw::math::vpu::Vector3(mBoxOrientation));
        lTransform.SetW(rw::math::vpu::Vector3(mBoxPos));
        CgsGeometric::Box lBox;
        lBox.Set(lTransform, rw::math::vpu::Vector3(mBoxSize * 0.5f), 0.0f);   // 0x820F2708, 0x82001CC0

        f32 lfRadius = rw::math::fpu::Max(rw::math::fpu::Max(mBoxSize.X(), mBoxSize.Y()), mBoxSize.Z()) * 5.0f;   // 0x820F2718

        CgsGeometric::AxisAlignedBox lBoundingBox;
        lBoundingBox.Set(rw::math::vpu::Vector3(mBoxPos) - VecFloat(lfRadius), rw::math::vpu::Vector3(mBoxPos) + VecFloat(lfRadius));
        CgsGeometric::Sphere lBoundingSphere;
        lBoundingSphere.Set(rw::math::vpu::Vector3(mBoxPos), lfRadius);

        lpDisplay->DrawBox(-lBox.GetDimensions(), lBox.GetDimensions(), lBox.GetTransform(), rw::RGBA(255, 255, 255, 255));
        lpDisplay->DrawSolidBox(-lBox.GetDimensions(), lBox.GetDimensions(), lBox.GetTransform(), rw::RGBA(255, 255, 255, 30));
        lpDisplay->DrawAxis(lBox.GetTransform());

        s32 liTotal = 0;
        s32 liSoup;
        // const_cast: the member is a const pointer (DWARF), and the query writes the map's result buffer.
        s32 liNumSoups = const_cast<TriangleCollisionManager*>(mpTriCollisionManager)->GetPolySoupListSpacialMap()->RunQuery(lBoundingBox);
        CgsGeometric::Triangle4 laTris[1024];
        for (liSoup = 0; liSoup < liNumSoups; ++liSoup)
        {
            const CgsGeometric::PolygonSoupLeafNode* lpSpacialNode = mpTriCollisionManager->GetPolySoupListSpacialMap()->GetPolygonSoupNodeForResult(liSoup);
            if (CgsGeometric::TestAxisAlignedBoxAxisAlignedBox(lpSpacialNode->mBox, lBoundingBox).GetBool())
            {
                liTotal += CgsGeometric::ExtractTriangle4ListIntersectingSphere(*lpSpacialNode->mpPolygonSoup, lBoundingSphere, &laTris[liTotal], 1024 - liTotal, 0);
            }
        }

        rw::math::vpu::Vector3 lTriContacts[32];
        rw::math::vpu::Vector3 lBoxContacts[32];
        rw::math::vpu::Vector3 lTriNormals[32];
        rw::math::vpu::Vector3 lBoxNormals[32];
        s32 liNumContacts;

        u64 luTotalTime = 0;
        miNumBoxTests = 0;

        for (s32 liTri4Index = 0; liTri4Index < liTotal; ++liTri4Index)
        {
            for (s32 liTriIndex = 0; liTriIndex < 4; ++liTriIndex)
            {
                if (laTris[liTri4Index].IsUsed(liTriIndex).GetBool())
                {
                    CgsGeometric::Triangle4::AOSTriangle lTriangle;
                    laTris[liTri4Index].GetAOSTriangle(liTriIndex, &lTriangle);
                    lpDisplay->DrawSolidTriangle(lTriangle.mVertex0, lTriangle.mVertex1, lTriangle.mVertex2, rw::RGBA(255, 0, 0, 50));
                    lpDisplay->DrawHollowTriangle(lTriangle.mVertex0, lTriangle.mVertex1, lTriangle.mVertex2, rw::RGBA(0, 0, 0, 255));

                    CgsGeometric::Triangle lTestTriangle(lTriangle.mVertex0, lTriangle.mVertex1, lTriangle.mVertex2);

                    u64 luStartTime = CgsSystem::GetSystemTimerBaseTime();
                    CgsGeometric::IntersectTriangleBox(lBox, lTestTriangle, 0.1f, rw::math::vpu::MaskScalar(true),   // 0x82004014
                                                       lTriNormals, lBoxNormals, lTriContacts, lBoxContacts, &liNumContacts, 32);
                    luTotalTime += CgsSystem::GetSystemTimerBaseTime() - luStartTime;
                    ++miNumBoxTests;

                    for (s32 liContactIndex = 0; liContactIndex < liNumContacts; ++liContactIndex)
                    {
                        lpDisplay->DrawPoint(lTriContacts[liContactIndex], rw::RGBA(255, 255, 0, 255));
                        lpDisplay->DrawPoint(lBoxContacts[liContactIndex], rw::RGBA(255, 0, 255, 255));
                        lpDisplay->DrawLine(lTriContacts[liContactIndex], lBoxContacts[liContactIndex], rw::RGBA(255, 255, 255, 255));
                        lpDisplay->DrawArrow(lTriContacts[liContactIndex], lTriContacts[liContactIndex] + lTriNormals[liContactIndex], rw::RGBA(255, 0, 0, 255));
                    }
                }
            }
        }

        muBoxTestCycles = static_cast<u32>((luTotalTime * 0xCCCCCCCCu) / CgsSystem::GetSystemTimerFrequency());
        mfBoxTestTime = static_cast<f32>(static_cast<f64>(luTotalTime * 1000) / static_cast<f64>(CgsSystem::GetSystemTimerFrequency()));
        mfBoxTestPercent = static_cast<f32>(static_cast<f64>(luTotalTime * 6000) / static_cast<f64>(CgsSystem::GetSystemTimerFrequency()));
        muBoxTestCyclesPerTriangle = muBoxTestCycles / static_cast<u32>(miNumBoxTests);
    }

    // ARTIST 0x828B3580 (DWARF :884). Sweeps the test sphere along its velocity and draws the triangles near the path and each contact.
    void TriangleCollisionDebugComponent::TestPolySoupSweptSphereCollision(
        CgsDev::Debug3DImmediateRender* lp3DDisplay,
        CgsDev::Debug2DImmediateRender* lp2DDisplay)
    {
        if (mbNeedToInitSweptSpherePos)
        {
            mSweptSpherePos = rw::math::fpu::Vector3Template<f32>(3027.28f, -2.522f, -1945.551f);   // 0x820F47AC, 0x820F47A8, 0x820F47A4
            mbNeedToInitSweptSpherePos = false;
        }

        if (lp2DDisplay)
        {
            // 50.0f 0x820138DC, 12.0f 0x82013FB0
            lp2DDisplay->DrawText("Testing polygon soup swept sphere collision", 50.0f, 50.0f, 12.0f, rw::RGBA(255, 255, 255, 255));
        }

        f32 lfSweptSphereRadius = (mSweptSphereSize * 2.0f + rw::math::fpu::Magnitude(mSweptSphereVelocity)) * 1.05f;   // 0x82001D9C, 0x82005448
        CgsGeometric::Sphere lBoundingSphere;
        lBoundingSphere.Set(rw::math::vpu::Vector3(mSweptSpherePos), lfSweptSphereRadius);

        CgsGeometric::AxisAlignedBox lBoundingBox;
        lBoundingBox.Set(rw::math::vpu::Vector3(mSweptSpherePos) - VecFloat(lfSweptSphereRadius), rw::math::vpu::Vector3(mSweptSpherePos) + VecFloat(lfSweptSphereRadius));

        if (lp3DDisplay)
        {
            lp3DDisplay->DrawSphere(rw::math::vpu::Vector3(mSweptSpherePos), mSweptSphereSize, rw::RGBA(0, 0, 255, 255));
            lp3DDisplay->DrawArrow(rw::math::vpu::Vector3(mSweptSpherePos), rw::math::vpu::Vector3(mSweptSpherePos + mSweptSphereVelocity), rw::RGBA(255, 0, 255, 255));
        }

        CgsGeometric::SweptSphere lSweptSphere;
        VecFloat lSweptSphereLength;
        rw::math::vpu::Vector3 lSweptSphereDir;
        lSweptSphereLength = rw::math::vpu::NormalizeReturnMagnitude(rw::math::vpu::Vector3(mSweptSphereVelocity), lSweptSphereDir);
        if (lSweptSphereLength <= 0.00001f)   // 0x82004884
        {
            lSweptSphereDir = rw::math::vpu::GetVector3_XAxis();
        }
        lSweptSphere.Set(rw::math::vpu::Vector3(mSweptSpherePos), mSweptSphereSize, lSweptSphereDir, lSweptSphereLength);

        s32 liTotal = 0;
        s32 liSoup;
        // const_cast: the member is a const pointer (DWARF), and the query writes the map's result buffer.
        s32 liNumSoups = const_cast<TriangleCollisionManager*>(mpTriCollisionManager)->GetPolySoupListSpacialMap()->RunQuery(lBoundingBox);
        CgsGeometric::Triangle4 laTris[1024];
        for (liSoup = 0; liSoup < liNumSoups; ++liSoup)
        {
            const CgsGeometric::PolygonSoupLeafNode* lpSpacialNode = mpTriCollisionManager->GetPolySoupListSpacialMap()->GetPolygonSoupNodeForResult(liSoup);
            if (CgsGeometric::TestAxisAlignedBoxAxisAlignedBox(lpSpacialNode->mBox, lBoundingBox).GetBool())
            {
                liTotal += CgsGeometric::ExtractTriangle4ListIntersectingSphere(*lpSpacialNode->mpPolygonSoup, lBoundingSphere, &laTris[liTotal], 1024 - liTotal, 0);
            }
        }

        rw::math::vpu::Vector3Plus lTriContact;
        rw::math::vpu::Vector3Plus lSphereContact;
        rw::math::vpu::Vector3 lTriNormal;
        rw::math::vpu::Vector3 lSphereNormal;

        s32 liTri4Index;
        for (liTri4Index = 0; liTri4Index < liTotal; ++liTri4Index)
        {
            for (s32 liTriIndex = 0; liTriIndex < 4; ++liTriIndex)
            {
                if (laTris[liTri4Index].IsUsed(liTriIndex).GetBool())
                {
                    CgsGeometric::Triangle4::AOSTriangle lTriangle;
                    laTris[liTri4Index].GetAOSTriangle(liTriIndex, &lTriangle);
                    if (lp3DDisplay)
                    {
                        lp3DDisplay->DrawSolidTriangle(lTriangle.mVertex0, lTriangle.mVertex1, lTriangle.mVertex2, rw::RGBA(255, 0, 0, 50));
                        lp3DDisplay->DrawHollowTriangle(lTriangle.mVertex0, lTriangle.mVertex1, lTriangle.mVertex2, rw::RGBA(0, 0, 0, 255));
                    }

                    CgsGeometric::Triangle lTestTriangle(lTriangle.mVertex0, lTriangle.mVertex1, lTriangle.mVertex2);
                    if (CgsGeometric::IntersectTriangleSweptSphere(lSweptSphere, lTestTriangle, lTriNormal, lSphereNormal, lSphereContact, lTriContact).GetBool())
                    {
                        if (lp3DDisplay)
                        {
                            lp3DDisplay->DrawPoint(lTriContact.GetVector3(), rw::RGBA(255, 255, 0, 255));
                            lp3DDisplay->DrawPoint(lSphereContact.GetVector3(), rw::RGBA(255, 0, 255, 255));
                            lp3DDisplay->DrawLine(lTriContact.GetVector3(), lSphereContact.GetVector3(), rw::RGBA(255, 255, 255, 255));
                            lp3DDisplay->DrawArrow(lTriContact.GetVector3(), lTriContact.GetVector3() + lTriNormal, rw::RGBA(255, 0, 0, 255));
                        }
                    }
                }
            }
        }
    }

    // ARTIST 0x828AAD50. Rebuild only when the menu-selected level count changes.
    // The 2 MiB backing store is retained for the component's lifetime; subsequent
    // rebuilds rewind the same LinearMalloc arena before carving the map.
    void TriangleCollisionDebugComponent::BuildSpacialMap()
    {
        // PS3 0xC49588 / ARTIST (cmpw miLastNumLevels, miNumLevels @0x828AAD70) wrap the rebuild.
        if (miLastNumLevels != miNumLevels)
        {
            miLastNumLevels = miNumLevels;
            if (mpcSpacialBuffer == 0)
            {
                mpcSpacialBuffer = new char[KI_SPACIAL_BUFFER_SIZE];
                mMalloc.Construct();
                mMalloc.Create(mpcSpacialBuffer, KI_SPACIAL_BUFFER_SIZE);
                mMalloc.SetAlignment(16);
            }
            else
            {
                mMalloc.FreeAll();
            }
            // The original member is const-qualified in DecFIGS, while ARTIST calls the
            // map's mutating BuildSpacialPartition through that stored manager pointer.
            // Remove only that qualification to reach the existing typed mutator.
            TriangleCollisionManager* lpManager =
                const_cast<TriangleCollisionManager*>(mpTriCollisionManager);
            lpManager->GetPolySoupListSpacialMap()->BuildSpacialPartition(
                &mMalloc, miNumLevels, 0x800);
            miMemUse = static_cast<s32>(mMalloc.GetUsage());
        }
    }

    // ARTIST 0x828AAE08 (DWARF :1296). Three points behind a plane hide the polygon. Every pass reads the first plane (this + 0x10), and a
    // four-cornered polygon with all its points behind it stays visible.
    bool TriangleCollisionDebugComponent::IsPolyVisible(
        const rw::math::vpu::Vector3* lpaPolyPoints,
        s32 liNumPoints,
        CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        for (u32 luPlane = 0; luPlane < 6; ++luPlane)
        {
            s32 liPoint;
            s32 liNumPointsOutside = 0;
            rw::collision::Plane lPlane;

            for (liPoint = 0; liPoint < liNumPoints; ++liPoint)
            {
                lPlane = mViewFrustum.GetPlane(0);
                rw::math::vpu::Vector3 lLookAt = rw::math::vpu::Normalize(lPlane.GetNormal());
                rw::math::vpu::Vector3 lCamToPoint = lpaPolyPoints[liPoint] - lpDisplay->GetCameraPosition();

                if (rw::math::vpu::Dot(lCamToPoint, lLookAt) < 0.0f)   // 0x82001CC0
                {
                    ++liNumPointsOutside;
                }
            }

            if (liNumPointsOutside == 3)
            {
                return false;
            }
        }

        return true;
    }

    // ARTIST 0x828AAFC0. DrawPolySoupPoly calls this class-scoped routine with the
    // renderer in r3 (no component `this`); each registered callback receives the
    // original geometry, normal, surface tag, and polygon index after its user data.
    void TriangleCollisionDebugComponent::DrawCollisionPoly(
        CgsDev::Debug3DImmediateRender* lpRenderer,
        const rw::math::vpu::Vector3* lapVertices,
        s32 liNumVertices,
        rw::math::vpu::Vector3 lrNormal,
        u32 luSurfaceTag,
        s32 liPolyIndex)
    {
        for (s32 liCallback = 0; liCallback < siNumDrawPolyCallbacks; ++liCallback)
        {
            DrawCollisionPolyCallbackData& lrCallback =
                GetDrawCollisionPolyCallback(liCallback);
            lrCallback.GetCallback()(lpRenderer,
                                     lrCallback.GetUserData(),
                                     lapVertices,
                                     liNumVertices,
                                     lrNormal,
                                     luSurfaceTag,
                                     liPolyIndex);
        }
    }

    // ARTIST 0x828AAA68. Register each original field, its range/step/read-only rule, then
    // seed the two test-position refresh flags and copy the live spatial-map level count.
    void TriangleCollisionDebugComponent::OnActivate()
    {
        RegisterVariable(&mbDrawPolySoups, "Draw collision world");
        RegisterVariable(&mbDrawSoupAabbs, "Draw soup AABBs");

        RegisterVariable(&mfSoupDrawDistance, "Draw distance");
        SetRange(&mfSoupDrawDistance, 0.5f, 100.0f);
        SetStep(&mfSoupDrawDistance, 0.5f);

        RegisterVariable(&mbDrawEdgeCosines, "Draw edge cosines");
        RegisterVariable(&mbTestSweptSphere, "Test swept sphere collision");

        RegisterVariable(&mSweptSpherePos.X(), "S.Sphere X pos");
        SetStep(&mSweptSpherePos.X(), 0.25f);
        RegisterVariable(&mSweptSpherePos.Y(), "S.Sphere Y pos");
        SetStep(&mSweptSpherePos.Y(), 0.25f);
        RegisterVariable(&mSweptSpherePos.Z(), "S.Sphere Z pos");
        SetStep(&mSweptSpherePos.Z(), 0.25f);
        RegisterVariable(&mSweptSphereSize, "S.Sphere Radius");
        SetStep(&mSweptSphereSize, 0.05f);
        RegisterVariable(&mSweptSphereVelocity.X(), "S.Sphere X vel");
        SetStep(&mSweptSphereVelocity.X(), 0.05f);
        RegisterVariable(&mSweptSphereVelocity.Y(), "S.Sphere Y vel");
        SetStep(&mSweptSphereVelocity.Y(), 0.05f);
        RegisterVariable(&mSweptSphereVelocity.Z(), "S.Sphere Z vel");
        SetStep(&mSweptSphereVelocity.Z(), 0.05f);

        RegisterVariable(&miNumListsSearched, "Num lists searched");
        SetReadOnly(&miNumListsSearched, true);
        RegisterVariable(&miNumLevels, "Num spacial levels");
        SetRange(&miNumLevels, 1, KI_MAX_NUM_LEVELS);
        RegisterVariable(&miMemUse, "Spacial map memory use");
        SetReadOnly(&miMemUse, true);
        RegisterVariable(&miMaxLevelToDraw, "Max Draw Spacial Level");
        SetRange(&miMaxLevelToDraw, 0, KI_MAX_NUM_LEVELS);
        RegisterVariable(&miMinLevelToDraw, "Min Draw Spacial Level");
        SetRange(&miMinLevelToDraw, 0, KI_MAX_NUM_LEVELS);

        mbNeedToInitSpherePos = true;
        mbNeedToInitLinePosition = true;
        const s32 liNumLevels =
            mpTriCollisionManager->GetPolySoupListSpacialMap()->GetNumLevels();
        miLastNumLevels = liNumLevels;
        miNumLevels = liNumLevels;
    }
}
