#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"  // the immediate renderer Dispatch2D replays into
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"

#include <cmath>

// CgsDev::DebugRender - buffered debug-render bodies. DrawX queues a byte-image event under its
// ARTIST type ID; the dispatchers walk their queues and replay into the immediate renderers.
// Reconstructed from the X360 ARTIST build (see CgsDebugRender.h for addresses). The events are POD and
// passed to the queue as CgsModule::Event* by reinterpret (the queue stores them by byte image).

namespace CgsDev
{
    namespace
    {
        rw::RGBA MakeImmediateColour(RGBA lColour)
        {
            // CgsDev::RGBA is rw::RGBA itself (DWARF CgsDebugRenderCommon.h): the queued
            // event colour passes straight through.
            return lColour;
        }

        Vector3 MakeVector3(f32 lfX, f32 lfY, f32 lfZ)
        {
            { const Vector3 lResult(rw::math::vpu::Vector4(lfX, lfY, lfZ, 0.0f).mV); return lResult; }
        }

        Matrix44Affine MakeTransform(const Internal::CInEventDrawAxis& lrEvent)
        {
            Matrix44Affine lTransform;
            {
                const Vector3 lAggregateValue(rw::math::vpu::Vector4(lrEvent.mfRtX, lrEvent.mfRtY, lrEvent.mfRtZ, 0.0f).mV);
                lTransform.xAxis = lAggregateValue;
            }
            {
                const Vector3 lAggregateValue(rw::math::vpu::Vector4(lrEvent.mfUpX, lrEvent.mfUpY, lrEvent.mfUpZ, 0.0f).mV);
                lTransform.yAxis = lAggregateValue;
            }
            {
                const Vector3 lAggregateValue(rw::math::vpu::Vector4(lrEvent.mfAtX, lrEvent.mfAtY, lrEvent.mfAtZ, 0.0f).mV);
                lTransform.zAxis = lAggregateValue;
            }
            {
                const Vector3 lAggregateValue(rw::math::vpu::Vector4(lrEvent.mfPosX, lrEvent.mfPosY, lrEvent.mfPosZ, 1.0f).mV);
                lTransform.wAxis = lAggregateValue;
            }
            return lTransform;
        }

        template <typename BoxEvent>
        Matrix44Affine MakeBoxTransform(const BoxEvent& lrEvent)
        {
            Matrix44Affine lTransform;
            {
                const Vector3 lAggregateValue(rw::math::vpu::Vector4(lrEvent.mfRtX, lrEvent.mfRtY, lrEvent.mfRtZ, 0.0f).mV);
                lTransform.xAxis = lAggregateValue;
            }
            {
                const Vector3 lAggregateValue(rw::math::vpu::Vector4(lrEvent.mfUpX, lrEvent.mfUpY, lrEvent.mfUpZ, 0.0f).mV);
                lTransform.yAxis = lAggregateValue;
            }
            {
                const Vector3 lAggregateValue(rw::math::vpu::Vector4(lrEvent.mfAtX, lrEvent.mfAtY, lrEvent.mfAtZ, 0.0f).mV);
                lTransform.zAxis = lAggregateValue;
            }
            {
                const Vector3 lAggregateValue(rw::math::vpu::Vector4(lrEvent.mfPosX, lrEvent.mfPosY, lrEvent.mfPosZ, 1.0f).mV);
                lTransform.wAxis = lAggregateValue;
            }
            return lTransform;
        }

        template <typename BoxEvent>
        void FillAxisAlignedBoxEvent(BoxEvent& lrEvent, Vector3 lMin, Vector3 lMax, RGBA lColour)
        {
            lrEvent.mfInfX = lMin.mV.x;
            lrEvent.mfInfY = lMin.mV.y;
            lrEvent.mfInfZ = lMin.mV.z;
            lrEvent.mfSupX = lMax.mV.x;
            lrEvent.mfSupY = lMax.mV.y;
            lrEvent.mfSupZ = lMax.mV.z;
            lrEvent.mColour = lColour;
        }
    }

    // X360 DebugManager::Construct @0x828332C0 constructs the pair inline, 2D queue (+0x4010)
    // first, then the 3D queue (+0).
    void DebugRender::Construct()
    {
        m2DQueue.Construct();
        m3DQueue.Construct();
    }

    void DebugRender::Clear()
    {
        m3DQueue.Clear();
        m2DQueue.Clear();
    }

    void DebugRender::Destruct()
    {
        m3DQueue.Destruct();
        m2DQueue.Destruct();
    }

    // --- Buffered 3D publishers ---------------------------------------------------------------

    void DebugRender::DrawText(Vector3 lPosition, const char* lpcText, f32 lfScale, RGBA lColour)
    {
        m3DQueue.AddStringEventSafe(lpcText, Internal::E_INEVENT_3D_STRING);
        Internal::CInEventDrawText lEvent;
        lEvent.mfX = lPosition.mV.x;
        lEvent.mfY = lPosition.mV.y;
        lEvent.mfZ = lPosition.mV.z;
        lEvent.mfSize = lfScale;
        lEvent.mColour = lColour;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_TEXT);
    }

    void DebugRender::DrawLine(Vector3 lFrom, Vector3 lTo, RGBA lColour)
    {
        Internal::CInEventDrawLine lEvent;
        lEvent.mfX1 = lFrom.X();
        lEvent.mfY1 = lFrom.Y();
        lEvent.mfZ1 = lFrom.Z();
        lEvent.mfX2 = lTo.X();
        lEvent.mfY2 = lTo.Y();
        lEvent.mfZ2 = lTo.Z();
        lEvent.mColour = lColour;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_LINE);
    }

    void DebugRender::DrawPoint(Vector3 lPosition, RGBA lColour)
    {
        Internal::CInEventDrawPoint lEvent;
        lEvent.mfX = lPosition.mV.x;
        lEvent.mfY = lPosition.mV.y;
        lEvent.mfZ = lPosition.mV.z;
        lEvent.mColour = lColour;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_POINT);
    }

    void DebugRender::DrawQuad(Vector3 lA, Vector3 lB, Vector3 lC, Vector3 lD, RGBA lColour)
    {
        Internal::CInEventDrawQuad lEvent;
        lEvent.mfX1 = lA.X(); lEvent.mfY1 = lA.Y(); lEvent.mfZ1 = lA.Z();
        lEvent.mfX2 = lB.X(); lEvent.mfY2 = lB.Y(); lEvent.mfZ2 = lB.Z();
        lEvent.mfX3 = lC.X(); lEvent.mfY3 = lC.Y(); lEvent.mfZ3 = lC.Z();
        lEvent.mfX4 = lD.X(); lEvent.mfY4 = lD.Y(); lEvent.mfZ4 = lD.Z();
        lEvent.mColour = lColour;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_QUAD);
    }

    void DebugRender::DrawSolidQuad(Vector3 lA, Vector3 lB, Vector3 lC, Vector3 lD, RGBA lColour)
    {
        Internal::CInEventDrawQuad lEvent;
        lEvent.mfX1 = lA.X(); lEvent.mfY1 = lA.Y(); lEvent.mfZ1 = lA.Z();
        lEvent.mfX2 = lB.X(); lEvent.mfY2 = lB.Y(); lEvent.mfZ2 = lB.Z();
        lEvent.mfX3 = lC.X(); lEvent.mfY3 = lC.Y(); lEvent.mfZ3 = lC.Z();
        lEvent.mfX4 = lD.X(); lEvent.mfY4 = lD.Y(); lEvent.mfZ4 = lD.Z();
        lEvent.mColour = lColour;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_SOLID_QUAD);
    }

    void DebugRender::DrawAngleDeg(Vector3 lPosition, f32 lfAngle, RGBA lColour)
    {
        DrawAngleRad(lPosition, lfAngle * 0.01745329251994329577f, lColour);
    }

    void DebugRender::DrawAngleRad(Vector3 lPosition, f32 lfAngle, RGBA lColour)
    {
        Internal::CInEventDrawAngle lEvent;
        lEvent.mfX = lPosition.mV.x;
        lEvent.mfY = lPosition.mV.y;
        lEvent.mfZ = lPosition.mV.z;
        lEvent.mfAngle = lfAngle;
        lEvent.mColour = lColour;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_ANGLE);
    }

    void DebugRender::DrawAxis(Matrix44Affine lTransform)
    {
        Internal::CInEventDrawAxis lEvent;
        lEvent.mfAtX = lTransform.zAxis.mV.x;
        lEvent.mfAtY = lTransform.zAxis.mV.y;
        lEvent.mfAtZ = lTransform.zAxis.mV.z;
        lEvent.mfUpX = lTransform.yAxis.mV.x;
        lEvent.mfUpY = lTransform.yAxis.mV.y;
        lEvent.mfUpZ = lTransform.yAxis.mV.z;
        lEvent.mfRtX = lTransform.xAxis.mV.x;
        lEvent.mfRtY = lTransform.xAxis.mV.y;
        lEvent.mfRtZ = lTransform.xAxis.mV.z;
        lEvent.mfPosX = lTransform.wAxis.mV.x;
        lEvent.mfPosY = lTransform.wAxis.mV.y;
        lEvent.mfPosZ = lTransform.wAxis.mV.z;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_AXIS);
    }

    void DebugRender::DrawSphere(Vector3 lCentre, f32 lfRadius, RGBA lColour)
    {
        Internal::CInEventDrawSphere lEvent;
        lEvent.mfX = lCentre.X();
        lEvent.mfY = lCentre.Y();
        lEvent.mfZ = lCentre.Z();
        lEvent.mfRadius = lfRadius;
        lEvent.mColour = lColour;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_SPHERE);
    }

    void DebugRender::DrawSolidSphere(Vector3 lCentre, f32 lfRadius, RGBA lColour)
    {
        Internal::CInEventDrawSolidSphere lEvent;
        lEvent.mfX = lCentre.X();
        lEvent.mfY = lCentre.Y();
        lEvent.mfZ = lCentre.Z();
        lEvent.mfRadius = lfRadius;
        lEvent.mColour = lColour;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_SOLID_SPHERE);
    }

    void DebugRender::DrawHollowSphere(Vector3 lCentre, f32 lfRadius, RGBA lColour)
    {
        Internal::CInEventDrawHollowSphere lEvent;
        lEvent.mfX = lCentre.X();
        lEvent.mfY = lCentre.Y();
        lEvent.mfZ = lCentre.Z();
        lEvent.mfRadius = lfRadius;
        lEvent.mColour = lColour;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_HOLLOW_SPHERE);
    }

    void DebugRender::DrawCircle(Matrix44Affine lTransform, f32 lfRadius, RGBA lColour)
    {
        DrawCircle(MakeVector3(lTransform.wAxis.mV.x, lTransform.wAxis.mV.y, lTransform.wAxis.mV.z),
                   MakeVector3(lTransform.zAxis.mV.x, lTransform.zAxis.mV.y, lTransform.zAxis.mV.z),
                   lfRadius, lColour);
    }

    void DebugRender::DrawCircle(Vector3 lCentre, Vector3 lNormal, f32 lfRadius, RGBA lColour)
    {
        Internal::CInEventDrawCircle lEvent;
        lEvent.mfPosX = lCentre.X();
        lEvent.mfPosY = lCentre.Y();
        lEvent.mfPosZ = lCentre.Z();
        lEvent.mfDirX = lNormal.X();
        lEvent.mfDirY = lNormal.Y();
        lEvent.mfDirZ = lNormal.Z();
        lEvent.mfRadius = lfRadius;
        lEvent.mColour = lColour;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_CIRCLE);
    }

    void DebugRender::DrawBox(Vector3 lMin, Vector3 lMax, const Matrix44Affine& lTransform, RGBA lColour)
    {
        Internal::CInEventDrawBox lEvent;
        lEvent.mfPosX = lTransform.Pos().X();
        lEvent.mfPosY = lTransform.Pos().Y();
        lEvent.mfPosZ = lTransform.Pos().Z();
        lEvent.mfAtX = lTransform.At().X();
        lEvent.mfAtY = lTransform.At().Y();
        lEvent.mfAtZ = lTransform.At().Z();
        lEvent.mfUpX = lTransform.Up().X();
        lEvent.mfUpY = lTransform.Up().Y();
        lEvent.mfUpZ = lTransform.Up().Z();
        lEvent.mfRtX = lTransform.Right().X();
        lEvent.mfRtY = lTransform.Right().Y();
        lEvent.mfRtZ = lTransform.Right().Z();
        lEvent.mfInfX = lMin.X();
        lEvent.mfInfY = lMin.Y();
        lEvent.mfInfZ = lMin.Z();
        lEvent.mfSupX = lMax.X();
        lEvent.mfSupY = lMax.Y();
        lEvent.mfSupZ = lMax.Z();
        lEvent.mColour = lColour;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_BOX);
    }

    void DebugRender::DrawBox(Vector3 lMin, Vector3 lMax, RGBA lColour)
    {
        Internal::CInEventDrawBoxAA lEvent;
        FillAxisAlignedBoxEvent(lEvent, lMin, lMax, lColour);
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_BOX_AA);
    }

    void DebugRender::DrawSolidBox(Vector3 lMin, Vector3 lMax,
                                   const Matrix44Affine& lTransform, RGBA lColour)
    {
        Internal::CInEventDrawSolidBox lEvent;
        lEvent.mfPosX = lTransform.Pos().X();
        lEvent.mfPosY = lTransform.Pos().Y();
        lEvent.mfPosZ = lTransform.Pos().Z();
        lEvent.mfAtX = lTransform.At().X();
        lEvent.mfAtY = lTransform.At().Y();
        lEvent.mfAtZ = lTransform.At().Z();
        lEvent.mfUpX = lTransform.Up().X();
        lEvent.mfUpY = lTransform.Up().Y();
        lEvent.mfUpZ = lTransform.Up().Z();
        lEvent.mfRtX = lTransform.Right().X();
        lEvent.mfRtY = lTransform.Right().Y();
        lEvent.mfRtZ = lTransform.Right().Z();
        lEvent.mfInfX = lMin.X();
        lEvent.mfInfY = lMin.Y();
        lEvent.mfInfZ = lMin.Z();
        lEvent.mfSupX = lMax.X();
        lEvent.mfSupY = lMax.Y();
        lEvent.mfSupZ = lMax.Z();
        lEvent.mColour = lColour;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_SOLID_BOX);
    }

    void DebugRender::DrawSolidBox(Vector3 lMin, Vector3 lMax, RGBA lColour)
    {
        Internal::CInEventDrawSolidBoxAA lEvent;
        FillAxisAlignedBoxEvent(lEvent, lMin, lMax, lColour);
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_SOLID_BOX_AA);
    }

    void DebugRender::DrawArrow(Vector3 lFrom, Vector3 lTo, RGBA lColour)
    {
        Internal::CInEventDrawArrow lEvent;
        lEvent.mfX1 = lFrom.X();
        lEvent.mfY1 = lFrom.Y();
        lEvent.mfZ1 = lFrom.Z();
        lEvent.mfX2 = lTo.X();
        lEvent.mfY2 = lTo.Y();
        lEvent.mfZ2 = lTo.Z();
        lEvent.mColour = lColour;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_ARROW);
    }

    void DebugRender::DrawSolidArrow(Vector3 lFrom, Vector3 lTo, RGBA lColour)
    {
        Internal::CInEventDrawSolidArrow lEvent;
        lEvent.mfX1 = lFrom.X();
        lEvent.mfY1 = lFrom.Y();
        lEvent.mfZ1 = lFrom.Z();
        lEvent.mfX2 = lTo.X();
        lEvent.mfY2 = lTo.Y();
        lEvent.mfZ2 = lTo.Z();
        lEvent.mColour = lColour;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_SOLID_ARROW);
    }

    void DebugRender::DrawCapsule(Vector3 lStart, Vector3 lEnd, f32 lfRadius, RGBA lColour)
    {
        Internal::CInEventDrawCapsule lEvent;
        lEvent.mfX1 = lStart.X();
        lEvent.mfY1 = lStart.Y();
        lEvent.mfZ1 = lStart.Z();
        lEvent.mfX2 = lEnd.X();
        lEvent.mfY2 = lEnd.Y();
        lEvent.mfZ2 = lEnd.Z();
        lEvent.mColour = lColour;
        lEvent.mfRadius = lfRadius;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_CAPSULE);
    }

    void DebugRender::DrawCylinder(Vector3 lStart, Vector3 lEnd, f32 lfRadius, RGBA lColour)
    {
        Internal::CInEventDrawCylinder lEvent;
        lEvent.mfX1 = lStart.X();
        lEvent.mfY1 = lStart.Y();
        lEvent.mfZ1 = lStart.Z();
        lEvent.mfX2 = lEnd.X();
        lEvent.mfY2 = lEnd.Y();
        lEvent.mfZ2 = lEnd.Z();
        lEvent.mColour = lColour;
        lEvent.mfRadius = lfRadius;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_CYLINDER);
    }

    void DebugRender::DrawTriangle(Vector3 lA, Vector3 lB, Vector3 lC, RGBA lColour)
    {
        Internal::CInEventDrawTriangle lEvent;
        lEvent.mfX1 = lA.X(); lEvent.mfY1 = lA.Y(); lEvent.mfZ1 = lA.Z();
        lEvent.mfX2 = lB.X(); lEvent.mfY2 = lB.Y(); lEvent.mfZ2 = lB.Z();
        lEvent.mfX3 = lC.X(); lEvent.mfY3 = lC.Y(); lEvent.mfZ3 = lC.Z();
        lEvent.mColour = lColour;
        m3DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_3D_TRIANGLE);
    }

    void DebugRender::DrawWireTriangle(Vector3 lA, Vector3 lB, Vector3 lC, RGBA lColour)
    {
        DrawLine(lA, lB, lColour);
        DrawLine(lB, lC, lColour);
        DrawLine(lA, lC, lColour);
    }

    void DebugRender::DrawCross(Vector3 lPosition, f32 lfSize, RGBA lColour)
    {
        const f32 lfHalfSize = lfSize * 0.5f;
        DrawLine(MakeVector3(lPosition.mV.x - lfHalfSize, lPosition.mV.y, lPosition.mV.z),
                 MakeVector3(lPosition.mV.x + lfHalfSize, lPosition.mV.y, lPosition.mV.z), lColour);
        DrawLine(MakeVector3(lPosition.mV.x, lPosition.mV.y - lfHalfSize, lPosition.mV.z),
                 MakeVector3(lPosition.mV.x, lPosition.mV.y + lfHalfSize, lPosition.mV.z), lColour);
        DrawLine(MakeVector3(lPosition.mV.x, lPosition.mV.y, lPosition.mV.z - lfHalfSize),
                 MakeVector3(lPosition.mV.x, lPosition.mV.y, lPosition.mV.z + lfHalfSize), lColour);
    }

    void DebugRender::DrawBox(const f32* lpTransform, RGBA lColour,
                              Vector4 lMin, Vector4 lMax)
    {
        Matrix44Affine lTransform;
        {
            const Vector3 lAggregateValue(rw::math::vpu::Vector4(lpTransform[0], lpTransform[1], lpTransform[2], lpTransform[3]).mV);
            lTransform.xAxis = lAggregateValue;
        }
        {
            const Vector3 lAggregateValue(rw::math::vpu::Vector4(lpTransform[4], lpTransform[5], lpTransform[6], lpTransform[7]).mV);
            lTransform.yAxis = lAggregateValue;
        }
        {
            const Vector3 lAggregateValue(rw::math::vpu::Vector4(lpTransform[8], lpTransform[9], lpTransform[10], lpTransform[11]).mV);
            lTransform.zAxis = lAggregateValue;
        }
        {
            const Vector3 lAggregateValue(rw::math::vpu::Vector4(lpTransform[12], lpTransform[13], lpTransform[14], lpTransform[15]).mV);
            lTransform.wAxis = lAggregateValue;
        }
        DrawBox(MakeVector3(lMin.mV.x, lMin.mV.y, lMin.mV.z), MakeVector3(lMax.mV.x, lMax.mV.y, lMax.mV.z),
                lTransform, lColour);
    }

    void DebugRender::DrawLine(RGBA lColour, Vector3 lFrom, Vector3 lTo)
    {
        DrawLine(lFrom, lTo, lColour);
    }

    void DebugRender::DrawAxis(const f32* lpTransform)
    {
        Matrix44Affine lTransform;
        {
            const Vector3 lAggregateValue(rw::math::vpu::Vector4(lpTransform[0], lpTransform[1], lpTransform[2], lpTransform[3]).mV);
            lTransform.xAxis = lAggregateValue;
        }
        {
            const Vector3 lAggregateValue(rw::math::vpu::Vector4(lpTransform[4], lpTransform[5], lpTransform[6], lpTransform[7]).mV);
            lTransform.yAxis = lAggregateValue;
        }
        {
            const Vector3 lAggregateValue(rw::math::vpu::Vector4(lpTransform[8], lpTransform[9], lpTransform[10], lpTransform[11]).mV);
            lTransform.zAxis = lAggregateValue;
        }
        {
            const Vector3 lAggregateValue(rw::math::vpu::Vector4(lpTransform[12], lpTransform[13], lpTransform[14], lpTransform[15]).mV);
            lTransform.wAxis = lAggregateValue;
        }
        DrawAxis(lTransform);
    }

    void DebugRender::DrawSolidQuad(RGBA lColour, Vector3 lA, Vector3 lB, Vector3 lC, Vector3 lD)
    {
        DrawSolidQuad(lA, lB, lC, lD, lColour);
    }

    // ARTIST 0x8282A6F0: complete replay switch for all world-space event IDs.
    void DebugRender::Dispatch3D(Debug3DImmediateRender* lpRenderer, bool lbClear)
    {
        const char* lpcPendingString = "";
        const CgsModule::Event* lpEvent = 0;
        s32 liSize = 0;
        s32 liType = m3DQueue.GetFirstEvent(&lpEvent, &liSize);

        while (liType >= 0)
        {
            switch (liType)
            {
                case Internal::E_INEVENT_3D_STRING:
                    lpcPendingString = reinterpret_cast<const char*>(lpEvent);
                    break;
                case Internal::E_INEVENT_3D_TEXT:
                {
                    const Internal::CInEventDrawText& e = *reinterpret_cast<const Internal::CInEventDrawText*>(lpEvent);
                    lpRenderer->DrawText(MakeVector3(e.mfX, e.mfY, e.mfZ), lpcPendingString,
                                         e.mfSize, MakeImmediateColour(e.mColour));
                    break;
                }
                case Internal::E_INEVENT_3D_LINE:
                {
                    const Internal::CInEventDrawLine& e = *reinterpret_cast<const Internal::CInEventDrawLine*>(lpEvent);
                    lpRenderer->DrawLine(MakeVector3(e.mfX1, e.mfY1, e.mfZ1),
                                         MakeVector3(e.mfX2, e.mfY2, e.mfZ2), MakeImmediateColour(e.mColour));
                    break;
                }
                case Internal::E_INEVENT_3D_POINT:
                {
                    const Internal::CInEventDrawPoint& e = *reinterpret_cast<const Internal::CInEventDrawPoint*>(lpEvent);
                    lpRenderer->DrawPoint(MakeVector3(e.mfX, e.mfY, e.mfZ), MakeImmediateColour(e.mColour));
                    break;
                }
                case Internal::E_INEVENT_3D_QUAD:
                case Internal::E_INEVENT_3D_SOLID_QUAD:
                {
                    const Internal::CInEventDrawQuad& e = *reinterpret_cast<const Internal::CInEventDrawQuad*>(lpEvent);
                    const Vector3 a = MakeVector3(e.mfX1, e.mfY1, e.mfZ1);
                    const Vector3 b = MakeVector3(e.mfX2, e.mfY2, e.mfZ2);
                    const Vector3 c = MakeVector3(e.mfX3, e.mfY3, e.mfZ3);
                    const Vector3 d = MakeVector3(e.mfX4, e.mfY4, e.mfZ4);
                    if (liType == Internal::E_INEVENT_3D_QUAD)
                        lpRenderer->DrawQuad(a, b, c, d, MakeImmediateColour(e.mColour));
                    else
                        lpRenderer->DrawSolidQuad(a, b, c, d, MakeImmediateColour(e.mColour));
                    break;
                }
                case Internal::E_INEVENT_3D_ANGLE:
                {
                    const Internal::CInEventDrawAngle& e = *reinterpret_cast<const Internal::CInEventDrawAngle*>(lpEvent);
                    lpRenderer->DrawAngleRad(MakeVector3(e.mfX, e.mfY, e.mfZ), e.mfAngle,
                                             MakeImmediateColour(e.mColour));
                    break;
                }
                case Internal::E_INEVENT_3D_AXIS:
                {
                    const Internal::CInEventDrawAxis& e = *reinterpret_cast<const Internal::CInEventDrawAxis*>(lpEvent);
                    lpRenderer->DrawAxis(MakeTransform(e));
                    break;
                }
                case Internal::E_INEVENT_3D_SPHERE:
                case Internal::E_INEVENT_3D_SOLID_SPHERE:
                case Internal::E_INEVENT_3D_HOLLOW_SPHERE:
                {
                    const Internal::CInEventDrawSphere& e = *reinterpret_cast<const Internal::CInEventDrawSphere*>(lpEvent);
                    const Vector3 lCentre = MakeVector3(e.mfX, e.mfY, e.mfZ);
                    const rw::RGBA lColour = MakeImmediateColour(e.mColour);
                    if (liType == Internal::E_INEVENT_3D_SPHERE)
                        lpRenderer->DrawSphere(lCentre, e.mfRadius, lColour);
                    else if (liType == Internal::E_INEVENT_3D_SOLID_SPHERE)
                        lpRenderer->DrawSolidSphere(lCentre, e.mfRadius, lColour);
                    else
                        lpRenderer->DrawHollowSphere(lCentre, e.mfRadius, lColour);
                    break;
                }
                case Internal::E_INEVENT_3D_CIRCLE:
                {
                    const Internal::CInEventDrawCircle& e = *reinterpret_cast<const Internal::CInEventDrawCircle*>(lpEvent);
                    lpRenderer->DrawCircle(MakeVector3(e.mfPosX, e.mfPosY, e.mfPosZ),
                                           MakeVector3(e.mfDirX, e.mfDirY, e.mfDirZ), e.mfRadius,
                                           MakeImmediateColour(e.mColour));
                    break;
                }
                case Internal::E_INEVENT_3D_BOX:
                case Internal::E_INEVENT_3D_SOLID_BOX:
                {
                    const Internal::CInEventDrawBox& e = *reinterpret_cast<const Internal::CInEventDrawBox*>(lpEvent);
                    const Vector3 lMin = MakeVector3(e.mfInfX, e.mfInfY, e.mfInfZ);
                    const Vector3 lMax = MakeVector3(e.mfSupX, e.mfSupY, e.mfSupZ);
                    if (liType == Internal::E_INEVENT_3D_BOX)
                        lpRenderer->DrawBox(lMin, lMax, MakeBoxTransform(e), MakeImmediateColour(e.mColour));
                    else
                        lpRenderer->DrawSolidBox(lMin, lMax, MakeBoxTransform(e), MakeImmediateColour(e.mColour));
                    break;
                }
                case Internal::E_INEVENT_3D_BOX_AA:
                case Internal::E_INEVENT_3D_SOLID_BOX_AA:
                {
                    const Internal::CInEventDrawBoxAA& e = *reinterpret_cast<const Internal::CInEventDrawBoxAA*>(lpEvent);
                    const Vector3 lMin = MakeVector3(e.mfInfX, e.mfInfY, e.mfInfZ);
                    const Vector3 lMax = MakeVector3(e.mfSupX, e.mfSupY, e.mfSupZ);
                    if (liType == Internal::E_INEVENT_3D_BOX_AA)
                        lpRenderer->DrawBox(lMin, lMax, MakeImmediateColour(e.mColour));
                    else
                        lpRenderer->DrawSolidBox(lMin, lMax, MakeImmediateColour(e.mColour));
                    break;
                }
                case Internal::E_INEVENT_3D_ARROW:
                case Internal::E_INEVENT_3D_SOLID_ARROW:
                {
                    const Internal::CInEventDrawArrow& e = *reinterpret_cast<const Internal::CInEventDrawArrow*>(lpEvent);
                    const Vector3 lFrom = MakeVector3(e.mfX1, e.mfY1, e.mfZ1);
                    const Vector3 lTo = MakeVector3(e.mfX2, e.mfY2, e.mfZ2);
                    if (liType == Internal::E_INEVENT_3D_ARROW)
                        lpRenderer->DrawArrow(lFrom, lTo, MakeImmediateColour(e.mColour));
                    else
                        lpRenderer->DrawSolidArrow(lFrom, lTo, MakeImmediateColour(e.mColour));
                    break;
                }
                case Internal::E_INEVENT_3D_TRIANGLE:
                {
                    const Internal::CInEventDrawTriangle& e = *reinterpret_cast<const Internal::CInEventDrawTriangle*>(lpEvent);
                    lpRenderer->DrawTriangle(MakeVector3(e.mfX1, e.mfY1, e.mfZ1),
                                             MakeVector3(e.mfX2, e.mfY2, e.mfZ2),
                                             MakeVector3(e.mfX3, e.mfY3, e.mfZ3),
                                             MakeImmediateColour(e.mColour));
                    break;
                }
                case Internal::E_INEVENT_3D_CYLINDER:
                case Internal::E_INEVENT_3D_CAPSULE:
                {
                    const Internal::CInEventDrawCylinder& e = *reinterpret_cast<const Internal::CInEventDrawCylinder*>(lpEvent);
                    const Vector3 lFrom = MakeVector3(e.mfX1, e.mfY1, e.mfZ1);
                    const Vector3 lTo = MakeVector3(e.mfX2, e.mfY2, e.mfZ2);
                    if (liType == Internal::E_INEVENT_3D_CYLINDER)
                        lpRenderer->DrawCylinder(lFrom, lTo, e.mfRadius, MakeImmediateColour(e.mColour));
                    else
                        lpRenderer->DrawCapsule(lFrom, lTo, e.mfRadius, MakeImmediateColour(e.mColour));
                    break;
                }
                default:
                    CGS_FAIL("unknown event");
                    break;
            }

            liType = m3DQueue.GetNextEvent(lpEvent, &lpEvent, &liSize);
        }

        if (lbClear)
            m3DQueue.Clear();
    }

    // ARTIST 0x8282B1D0 queues the string followed by the typed text event.
    void DebugRender::Draw2DText(const char* lpcText, Vector2 lPosition,
                                 f32 lfScale, RGBA lColour)
    {
        m2DQueue.AddStringEventSafe(lpcText, Internal::E_INEVENT_2D_STRING);

        Internal::CInEventDrawText2D lEvent;
        lEvent.mfX     = lPosition.mV.x;
        lEvent.mfY     = lPosition.mV.y;
        lEvent.mfSize  = lfScale;
        lEvent.mColour = lColour;
        m2DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_2D_TEXT);
    }

    void DebugRender::Draw2DLine(Vector2 lStart, Vector2 lEnd, RGBA lColour)
    {
        Draw2DLine(lStart.mV.x, lStart.mV.y, lEnd.mV.x, lEnd.mV.y, lColour);
    }

    // X360 0x8282B340. The line angle is counter-clockwise in the logical screen plane;
    // screen Y grows downward, so the endpoint subtracts sin(angle) from the starting Y.
    void DebugRender::Draw2DLineAtAngle(Vector2 lv2Start, f32 lfAngleRad,
                                        f32 lfLength, RGBA lColour)
    {
        const Vector2 lv2End = rw::math::vpu::Vector2(lv2Start.mV.x + (std::cos(lfAngleRad) * lfLength),
            lv2Start.mV.y - (std::sin(lfAngleRad) * lfLength));
        Draw2DLine(lv2Start, lv2End, lColour);
    }

    // X360 0x8282B5C8. Both wing lines start at the arrow tip and differ by +/-135 degrees.
    void DebugRender::Draw2DArrowHead(Vector2 lv2Tip, f32 lfAngleRad,
                                      f32 lfLength, RGBA lColour)
    {
        const f32 lfWingAngle = 2.3561945f; // ARTIST flt_820DD7D8
        Draw2DLineAtAngle(lv2Tip, lfAngleRad + lfWingAngle, lfLength, lColour);
        Draw2DLineAtAngle(lv2Tip, lfAngleRad - lfWingAngle, lfLength, lColour);
    }

    // X360 0x8282B658. Draw the shaft, then the arrow head at its endpoint; the original scales
    // the head length by 0.25 (ARTIST flt_82003F40 == 0x3E800000).
    void DebugRender::Draw2DArrow(Vector2 lv2Start, f32 lfAngleRad,
                                  f32 lfLength, RGBA lColour)
    {
        const f32 lfDirectionX = std::cos(lfAngleRad);
        const f32 lfDirectionY = std::sin(lfAngleRad);
        const Vector2 lv2End = rw::math::vpu::Vector2(lv2Start.mV.x + lfLength * lfDirectionX,
            lv2Start.mV.y - lfLength * lfDirectionY);

        Draw2DLine(lv2Start, lv2End, lColour);
        Draw2DArrowHead(lv2End, lfAngleRad, lfLength * 0.25f, lColour);
    }

    // X360 0x8282B940. Convert the endpoint displacement to the console's screen-space angle,
    // then forward to the angle/length overload. The PPC body negates delta-Y before atan.
    void DebugRender::Draw2DArrow(Vector2 lv2Start, Vector2 lv2End, RGBA lColour)
    {
        const f32 lfDeltaX = lv2End.mV.x - lv2Start.mV.x;
        const f32 lfDeltaY = lv2End.mV.y - lv2Start.mV.y;
        const f32 lfLength = std::sqrt(lfDeltaX * lfDeltaX + lfDeltaY * lfDeltaY);
        const f32 lfAngleRad = std::atan2(-lfDeltaY, lfDeltaX);
        Draw2DArrow(lv2Start, lfAngleRad, lfLength, lColour);
    }

    // ARTIST 8282B2D8: v1 is position and v2 is size, copied without subtraction.
    void DebugRender::Draw2DBox(Vector2 lPosition, Vector2 lSize, RGBA lColour)
    {
        Internal::CInEventDrawBox2D lEvent;
        lEvent.mfX      = lPosition.mV.x;
        lEvent.mfY      = lPosition.mV.y;
        lEvent.mfWidth  = lSize.mV.x;
        lEvent.mfHeight = lSize.mV.y;
        lEvent.mColour  = lColour;
        m2DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_2D_BOX);
    }

    void DebugRender::Draw2DFrame(Vector2 lMin, Vector2 lMax, RGBA lColour)
    {
        Draw2DFrame(lMin.mV.x, lMin.mV.y, lMax.mV.x, lMax.mV.y, lColour);
    }

    // ARTIST 0x8282B250 builds a Vector2 from the scalar coordinates.
    void DebugRender::Draw2DText(const char* lpcText, f32 lfX, f32 lfY, f32 lfScale, RGBA lColour)
    {
        Draw2DText(lpcText, Vector2(lfX, lfY), lfScale, lColour);
    }

    // X360 Draw2DTextJustified 0x8282BAC0 (DWARF CgsDebugRender.cpp:672). Measure the string at
    // lfSize, shift the position LEFT by 0 / half / all of that width for LEFT / CENTRE / RIGHT,
    // then queue it exactly like Draw2DText (STRING event id 0, then the TEXT record id 1).
    //
    // The width model is the console's own and is a flat monospace estimate, not a font metric:
    //   width = strlen(text) * lfSize * 0.65        (flt_82097F40 == 0.65f, read off the image)
    //   CENTRE: x -= width * 0.5                    (flt_82001DA0 == 0.5f)
    //   RIGHT:  x -= width
    // The X360 inlines the strlen (a `lbz`/`addi`/`cmplwi` loop, no call), so it is spelled inline
    // here too rather than pulling rw::core::stdc::StringLength into this TU. Only the X lane is
    // written back (`vrlimi128 v0, v13, 8, 0` merges lane 0 alone), and the LEFT arm skips the
    // merge entirely -- so Y/Z/W ride through untouched in every case.
    //
    // ⚠️ NO NULL GUARD, deliberately: the console's first act is to dereference lpcText in the
    // length loop. Draw2DText above does guard, because its own X360 body does.
    //
    // This is the entry point BrnDirector::DebugPrinter::ActualPrint @0x821F71D8 draws every
    // Director debug line through, and the one Camera::Utils::Tweaker's readout uses.
    void DebugRender::Draw2DTextJustified(const char* lpcText, Vector2 lv2Position,
                                          Justification leJustification, f32 lfSize, RGBA lColour)
    {
        // Inlined string length (the console's own loop).
        u32 luLength = 0;
        while (lpcText[luLength] != '\0')
        {
            ++luLength;
        }

        const f32 lfWidth = static_cast<f32>(luLength) * lfSize * 0.65f;

        if (leJustification == E_JUSTIFY_CENTRE)
        {
            lv2Position.mV.x -= lfWidth * 0.5f;
        }
        else if (leJustification == E_JUSTIFY_RIGHT)
        {
            lv2Position.mV.x -= lfWidth;
        }

        m2DQueue.AddStringEventSafe(lpcText, Internal::E_INEVENT_2D_STRING);

        Internal::CInEventDrawText2D lEvent;
        lEvent.mfX     = lv2Position.mV.x;
        lEvent.mfY     = lv2Position.mV.y;
        lEvent.mfSize  = lfSize;
        lEvent.mColour = lColour;
        m2DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_2D_TEXT);
    }

    // X360 Draw2DLine (CInEventDrawLine2D, ID 2).
    void DebugRender::Draw2DLine(f32 lfX0, f32 lfY0, f32 lfX1, f32 lfY1, RGBA lColour)
    {
        Internal::CInEventDrawLine2D lEvent;
        lEvent.mfX1    = lfX0;
        lEvent.mfY1    = lfY0;
        lEvent.mfX2    = lfX1;
        lEvent.mfY2    = lfY1;
        lEvent.mColour = lColour;
        m2DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_2D_LINE);
    }

    void DebugRender::Draw2DBox(f32 lfMinX, f32 lfMinY, f32 lfMaxX, f32 lfMaxY, RGBA lColour)
    {
        Draw2DBox(rw::math::vpu::Vector2(lfMinX, lfMinY),
                  rw::math::vpu::Vector2(lfMaxX - lfMinX, lfMaxY - lfMinY), lColour);
    }

    void DebugRender::Draw2DFrame(f32 lfMinX, f32 lfMinY, f32 lfMaxX, f32 lfMaxY, RGBA lColour)
    {
        Internal::CInEventDrawFrame2D lEvent;
        lEvent.mfX = lfMinX;
        lEvent.mfY = lfMinY;
        lEvent.mfWidth = lfMaxX - lfMinX;
        lEvent.mfHeight = lfMaxY - lfMinY;
        lEvent.mColour = lColour;
        m2DQueue.AddEventSafe(lEvent, Internal::E_INEVENT_2D_FRAME);
    }

    // X360 Dispatch2D 0x8282A4B8: walk the queue, replaying each event into lpRenderer. A STRING event
    // is held and consumed by the next TEXT event (the X360 pairs them). Clears the queue when done.
    void DebugRender::Dispatch2D(Debug2DImmediateRender* lpRenderer, bool lbClear)
    {
        if (!lpRenderer)
            return;

        const char*             lpcPendingString = "";
        const CgsModule::Event* lpEvent          = 0;
        s32                     liSize           = 0;
        s32                     liType           = m2DQueue.GetFirstEvent(&lpEvent, &liSize);

        while (liType >= 0)
        {
            switch (liType)
            {
                case Internal::E_INEVENT_2D_STRING:
                    lpcPendingString = reinterpret_cast<const char*>(lpEvent);
                    break;

                case Internal::E_INEVENT_2D_TEXT:
                {
                    const Internal::CInEventDrawText2D* lpEv =
                        reinterpret_cast<const Internal::CInEventDrawText2D*>(lpEvent);
                    lpRenderer->DrawText(lpcPendingString, lpEv->mfX, lpEv->mfY, lpEv->mfSize, lpEv->mColour);
                    break;
                }

                case Internal::E_INEVENT_2D_LINE:
                {
                    const Internal::CInEventDrawLine2D* lpEv =
                        reinterpret_cast<const Internal::CInEventDrawLine2D*>(lpEvent);
                    Vector2 lv2Start = rw::math::vpu::Vector2(lpEv->mfX1, lpEv->mfY1);
                    Vector2 lv2End = rw::math::vpu::Vector2(lpEv->mfX2, lpEv->mfY2);
                    lpRenderer->DrawLine(lv2Start, lv2End, lpEv->mColour);
                    break;
                }

                case Internal::E_INEVENT_2D_BOX:
                {
                    const Internal::CInEventDrawBox2D* lpEv =
                        reinterpret_cast<const Internal::CInEventDrawBox2D*>(lpEvent);
                    lpRenderer->DrawBox(rw::math::vpu::Vector2(lpEv->mfX, lpEv->mfY),
                                        rw::math::vpu::Vector2(lpEv->mfWidth, lpEv->mfHeight), lpEv->mColour);
                    break;
                }

                case Internal::E_INEVENT_2D_FRAME:
                {
                    const Internal::CInEventDrawFrame2D* lpEv =
                        reinterpret_cast<const Internal::CInEventDrawFrame2D*>(lpEvent);
                    // ARTIST 0x8282A650..0x8282A678: the frame takes the event's position and size as they are stored
                    // (DWARF DrawFrame(Vector2 lPosition, Vector2 lSize, RGBA), the same pair DrawBox takes above).
                    lpRenderer->DrawFrame(rw::math::vpu::Vector2(lpEv->mfX, lpEv->mfY),
                                          rw::math::vpu::Vector2(lpEv->mfWidth, lpEv->mfHeight), lpEv->mColour);
                    break;
                }

                default:
                    CGS_FAIL("unknown event");
                    break;
            }

            liType = m2DQueue.GetNextEvent(lpEvent, &lpEvent, &liSize);
        }

        if (lbClear)
            m2DQueue.Clear();
    }
}
