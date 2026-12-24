#include "GameSource/Physics/VehicleManager/VehiclePhysics/B5PhysicsHandlingDebugComponent.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/RaceCarPhysics.h"   // RaceCarPhysics / Wheel::RoadContact
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "rw/math/vpu/vector2_operation.h"   // Vector2 operator+ / operator- (the tick marks of PlotCoefficientLabel / PlotSlipRatioLabel)
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/vpu/vector4_operation.h"  // VecFloat splats in the original world draw
#include "rw/math/vpu/matrix44_operation.h"
#include "rw/math/vpu/matrix44affine_operation.h"   // Inverse / TransformVector of the wheel directions

#include <vectorintrinsics.h>
#include <ppcintrinsics.h>
#include <cstddef>   // offsetof
#include <cmath>
#include <cstring>
#define CGS_ARTIST_B5PHYSICSHANDLINGDEBUGCOMPONENT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/VehiclePhysics/B5PhysicsHandlingDebugComponent.cpp"
// BrnPhysics::Vehicle::DebugComponent -- original per-car construction, active/simulation ticks,
// menu and grip-window lifecycle, and complete world/HUD display consumers.
//
// Every body here reaches its state through NAMED MEMBERS. The 1024-byte opaque slot the
// component used to be addressed through -- and the SlotField<T> offset seam that went with it --
// are gone: VehicleManager embeds `DebugComponent maRaceCarDebugComponent[8]` by value, so the
// elements are constructed, carry a live vptr, and index at the host stride.
#define CGS_ARTIST_WHEEL_H_FILE "..\\..\\..\\GameSource\\Physics/VehicleManager/VehiclePhysics/Wheel.h"
namespace BrnPhysics
{
namespace Vehicle
{
    namespace
    {
        // Scalar fsel lowering used by the original label/current-value clamps.
        // An unordered range subtraction chooses the range, as ARTIST does.
        f32 ClampGripLabel(f32 lfValue, f32 lfRange)
        {
            const f32 lfNonnegative = static_cast<f32>(__fsel(-lfValue, 0.0f, lfValue));
            return static_cast<f32>(__fsel(lfRange - lfNonnegative, lfNonnegative, lfRange));
        }
    }

    // ARTIST unnamed 825DA4A8, attested by the handling vtable at 820CF988.
    // These mirrors are refreshed while the component is active; the inertia
    // menu values are not applied back to the car by this update.
    void DebugComponent::Update()
    {
        mafInertia[0] = mpRaceCarPhysics->mLocalInverseInertia.xAxis.X() * 100.0f;
        mafInertia[1] = mpRaceCarPhysics->mLocalInverseInertia.yAxis.Y() * 100.0f;
        mafInertia[2] = mpRaceCarPhysics->mLocalInverseInertia.zAxis.Z() * 100.0f;

        // ARTIST loads the same COM-offset X lane three times (825DA59C, 825DA5A8, 825DA5B4).
        mafHackComOffset[0] = mpRaceCarPhysics->mpAttribs->mBaseAttribs.mCOMOffset.X();
        mafHackComOffset[1] = mpRaceCarPhysics->mpAttribs->mBaseAttribs.mCOMOffset.X();
        mafHackComOffset[2] = mpRaceCarPhysics->mpAttribs->mBaseAttribs.mCOMOffset.X();

        Engine* lpEngine = &mpRaceCarPhysics->mEngine;
        mfRPM                     = lpEngine->GetRPM();
        mfEngineDrive             = lpEngine->GetEngineDrive();
        mfReactionTorque          = lpEngine->GetReactionTorque();
        mfFlyWheelAngularVelocity = lpEngine->GetFlyWheelAngularVelocity();
        mfClutchDelay             = lpEngine->GetClutchDelay();
        mfClutchFactor            = lpEngine->GetClutchFactor();

        if (mbRenderFrontWheelsGripCurves)
            mFrontWheelsGripCurveWindow.Show();
        else
            mFrontWheelsGripCurveWindow.Hide();
        if (mbRenderRearWheelsGripCurves)
            mRearWheelsGripCurveWindow.Show();
        else
            mRearWheelsGripCurveWindow.Hide();
    }

    // ARTIST 825D9B38: all four suspension lines are drawn, then ground
    // contacts are marked only for wheels whose copied on-ground byte is set.
    void DebugComponent::DrawTractionLines(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        for (s32 liWheel = 0; liWheel < 4; ++liWheel)
        {
            Vector3 lStart;
            lStart.SetZero();
            Vector3 lEnd;
            lEnd.SetZero();
            mpRaceCarPhysics->GetTractionLine(static_cast<EVehicleDrivenWheel>(liWheel), lStart, lEnd);
            lpDisplay->DrawArrow(lStart, lEnd, rw::RGBA(255, 255, 255, 255));
            if (maRoadContacts[liWheel].mbIsOnGround)
                lpDisplay->DrawPoint(maRoadContacts[liWheel].mPosition, rw::RGBA(255, 0, 0, 255));
        }
    }

    // ARTIST 825B9110: the cached road normal is drawn with unit length.
    void DebugComponent::DrawTractionLineNormals(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        for (s32 liWheel = 0; liWheel < 4; ++liWheel)
        {
            const Wheel::RoadContact& lrContact = maRoadContacts[liWheel];
            if (lrContact.mbIsOnGround)
                lpDisplay->DrawArrow(lrContact.mPosition, lrContact.mPosition + lrContact.mNormal,
                                      rw::RGBA(255, 0, 0, 255));
        }
    }

    // ARTIST 826031A0; DWARF B5PhysicsHandlingDebugComponent.cpp:872 lpResults, :876 lLineStart / :877 lLineEnd.
    // The test ray comes from SimpleVehiclePhysics::GetAboveGroundTestLine (inlined here by the unity TU).
    void DebugComponent::DrawAboveGroundLineTest(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        const AboveGroundTestResult* lpResults = mpRaceCarPhysics->GetAboveGroundTestResult();
        Vector3 lLineStart;
        Vector3 lLineEnd;
        mpRaceCarPhysics->GetAboveGroundTestLine(lLineStart, lLineEnd);
        lpDisplay->DrawArrow(lLineStart, lLineEnd, rw::RGBA(255, 255, 255, 255));
        if (lpResults->mbValid)
        {
            lpDisplay->DrawPoint(lpResults->mIntersectionPosition, rw::RGBA(255, 0, 0, 255));
            lpDisplay->DrawArrow(lpResults->mIntersectionPosition,
                lpResults->mIntersectionPosition + lpResults->mIntersectionNormal, rw::RGBA(255, 0, 0, 255));
        }
    }

    // ARTIST 825B9170 reads the actual showtime deformation accumulators.
    void DebugComponent::RenderDeformationStats(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        char lacText[128];
        CgsCore::SPrintf(lacText, 128, "Average deformation: %f (limit: %f)",
                        static_cast<double>(msPlayerParams.mfDeformationScale),
                        static_cast<double>(msPlayerParams.mfDamageBudget));
        lpDisplay->DrawText(lacText, 100.0f, 100.0f, 20.0f, rw::RGBA(255, 255, 255, 255));
    }

    // ARTIST 825B92A8: the stored triangle is offset along its normal even
    // when it has not received a collision yet; there is no validity gate.
    void DebugComponent::DrawLastWallTriangle(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        CGS_ASSERT_AT(lpDisplay != 0, "lpDisplay != NULL", CGS_ARTIST_B5PHYSICSHANDLINGDEBUGCOMPONENT_FILE, 1532);
        // DWARF B5PhysicsHandlingDebugComponent.cpp:1535-1537. kvfLastWallTriDispl is a guarded VecFloat static
        // (0x825B9300 tests its guard, 0x825B9324 loads 0.04f from 0x82009B88); the alpha byte and radius are
        // .data statics: ku8LastWallTriAlpha at 0x82F2A4EC (0x40) and kfLastWallTriPointRadius at 0x82F2A4E8 (0.07f).
        static VecFloat kvfLastWallTriDispl(0.04f);
        static u8 ku8LastWallTriAlpha = 0x40;
        static f32 kfLastWallTriPointRadius = 0.07f;
        const Vector3 lDisplTriVertex0 = mLastWallTriangle.mVertex0 + mLastWallTriangle.mNormal * kvfLastWallTriDispl;
        const Vector3 lDisplTriVertex1 = mLastWallTriangle.mVertex1 + mLastWallTriangle.mNormal * kvfLastWallTriDispl;
        const Vector3 lDisplTriVertex2 = mLastWallTriangle.mVertex2 + mLastWallTriangle.mNormal * kvfLastWallTriDispl;
        lpDisplay->DrawSolidTriangle(lDisplTriVertex0, lDisplTriVertex1, lDisplTriVertex2, rw::RGBA(255, 0, 0, ku8LastWallTriAlpha));
        lpDisplay->DrawHollowTriangle(lDisplTriVertex0, lDisplTriVertex1, lDisplTriVertex2, rw::RGBA(255, 255, 255, 255));
        lpDisplay->DrawHollowSphere(lDisplTriVertex0, kfLastWallTriPointRadius, rw::RGBA(255, 255, 255, 255));
        lpDisplay->DrawHollowSphere(lDisplTriVertex1, kfLastWallTriPointRadius, rw::RGBA(255, 255, 255, 255));
        lpDisplay->DrawHollowSphere(lDisplTriVertex2, kfLastWallTriPointRadius, rw::RGBA(255, 255, 255, 255));
    }

    // ARTIST 825DA6A8: only the producer's applied flag gates each wheel;
    // retain the two reciprocal refinements and the fused endpoint offset.
    void DebugComponent::DrawSuspensionForces(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        CGS_ASSERT_AT(lpDisplay != 0, "lpDisplay != NULL", CGS_ARTIST_B5PHYSICSHANDLINGDEBUGCOMPONENT_FILE, 1369);
        // DWARF :1371; 2000.0f is the .data word 0x82F2A504 (read at 0x825DA728).
        static f32 KF_SUSPENSION_FORCE_DIVIDER = 2000.0f;
        for (u8 lu8Wheel = 0; lu8Wheel < 4; ++lu8Wheel)
        {
            if (mabSuspensionForceApplied[lu8Wheel])
            {
                Vector3 lWheelPos = mpRaceCarPhysics->GetWheelsWorldTransfrom(
                    static_cast<EVehicleDrivenWheel>(lu8Wheel), false).Pos();   // read late, 0x825DA758
                lpDisplay->DrawArrow(lWheelPos, lWheelPos + maSuspensionForces[lu8Wheel] / KF_SUSPENSION_FORCE_DIVIDER,
                                     rw::RGBA(255, 255, 255, 255));
                lpDisplay->DrawHollowSphere(lWheelPos, mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(lu8Wheel)).GetRadius(),
                                            rw::RGBA(255, 255, 255, 255));
            }
        }
    }

    // ARTIST 825DA7E8: three camera-facing rate bars at the vehicle, with
    // world-space titles. ARTIST directly calls Debug3D primitives here.
    // DWARF B5PhysicsHandlingDebugComponent.cpp:1411 lVehiclePos, :1414 lBase, :1417 lInvVP, :1418 lScreenUp,
    // :1419 lScreenRight, :1424-:1429 the six constants, :1431 lAngularVel, :1432 lTransform, then the pitch (:1436),
    // yaw (:1463) and roll (:1490) blocks. Constants (ARTIST): 2.0 0x82001D9C, 0.15 0x82094574, pitch 2.1 0x82092E78,
    // yaw 1.6 0x8200C6C8, roll 1.1 0x82004A1C, text 13.0 0x820951AC; the title offset -0.1 is 0x8200D530. The ARTIST
    // Inverse call (0x825B2628) takes the matrix alone where the tree's declaration also takes a determinant (header lead).
    void DebugComponent::DrawAngularVelocity(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        CGS_ASSERT_AT(lpDisplay != 0, "lpDisplay != NULL", CGS_ARTIST_B5PHYSICSHANDLINGDEBUGCOMPONENT_FILE, 1409);
        Vector3 lVehiclePos = mpRaceCarPhysics->GetGraphicsVehicleTransform().wAxis;
        Vector3 lBase = lVehiclePos;
        Vector4 lDeterminant;
        Matrix44 lInvVP = Inverse(lpDisplay->GetViewProjectionMatrix(), lDeterminant);
        Vector3 lScreenUp = lInvVP.yAxis;
        Vector3 lScreenRight = lInvVP.xAxis * (lpDisplay->GetVirtualScreenSize().Y() / lpDisplay->GetVirtualScreenSize().X());
        const f32 KF_ANGULAR_VELOCITY_SCALAR = 2.0f;   // 0x82001D9C
        const f32 KF_VELOCITY_BAR_HEIGHT = 0.15f;   // 0x82094574
        const f32 KF_PITCH_HEIGHT_ABOVE_CAR = 2.1f;   // 0x82092E78
        const f32 KF_YAW_HEIGHT_ABOVE_CAR = 1.6f;   // 0x8200C6C8
        const f32 KF_ROLL_HEIGHT_ABOVE_CAR = 1.1f;   // 0x82004A1C
        const f32 KF_ANGULAR_VEL_TEXT_SIZE = 13.0f;   // 0x820951AC
        Vector3 lAngularVel = mpRaceCarPhysics->GetAngularVelocity();
        Matrix44Affine lTransform = mpRaceCarPhysics->GetTransform();

        // Pitch: DWARF :1436 .. :1454; the rate is the angular velocity projected on the car's xAxis.
        Vector3 lPitchBase = lBase + rw::math::vpu::GetVector3_YAxis() * KF_PITCH_HEIGHT_ABOVE_CAR;
        f32 lfPitchVel = Dot(lAngularVel, lTransform.xAxis);
        f32 lfPitchScaled = lfPitchVel * KF_ANGULAR_VELOCITY_SCALAR;
        Vector3 lPitchLeftDelta = lScreenRight * rw::math::fpu::Min<f32>(lfPitchScaled, 0.0f);
        Vector3 lPitchRightDelta = lScreenRight * rw::math::fpu::Max<f32>(lfPitchScaled, 0.0f);
        Vector3 lPitchUpDelta = lScreenUp * KF_VELOCITY_BAR_HEIGHT;
        Vector3 lPitchDownDelta = lScreenUp * -KF_VELOCITY_BAR_HEIGHT;
        Vector3 lPitchBarBL = lPitchBase + lPitchLeftDelta + lPitchDownDelta;
        Vector3 lPitchBarBR = lPitchBase + lPitchRightDelta + lPitchDownDelta;
        Vector3 lPitchBarTR = lPitchBase + lPitchRightDelta + lPitchUpDelta;
        Vector3 lPitchBarTL = lPitchBase + lPitchLeftDelta + lPitchUpDelta;
        lpDisplay->DrawSolidQuad(lPitchBarBL, lPitchBarBR, lPitchBarTR, lPitchBarTL, rw::RGBA(255, 0, 0, 255));
        Vector3 lPitchBarLineT = lPitchBase + lPitchUpDelta;
        Vector3 lPitchBarLineB = lPitchBase + lPitchDownDelta;
        lpDisplay->DrawLine(lPitchBarLineT, lPitchBarLineB, rw::RGBA(255, 255, 255, 255));
        Vector3 lPitchTextPos = lPitchBase + lPitchUpDelta * 2.0f + lScreenRight * -0.1f;   // 0x8200D530
        lpDisplay->DrawText(lPitchTextPos, "Pitch", KF_ANGULAR_VEL_TEXT_SIZE, rw::RGBA(255, 0, 0, 255));

        // Yaw: DWARF :1463 .. :1481; the rate is the angular velocity projected on the car's yAxis.
        Vector3 lYawBase = lBase + rw::math::vpu::GetVector3_YAxis() * KF_YAW_HEIGHT_ABOVE_CAR;
        f32 lfYawVel = Dot(lAngularVel, lTransform.yAxis);
        f32 lfYawScaled = lfYawVel * KF_ANGULAR_VELOCITY_SCALAR;
        Vector3 lYawLeftDelta = lScreenRight * rw::math::fpu::Min<f32>(lfYawScaled, 0.0f);
        Vector3 lYawRightDelta = lScreenRight * rw::math::fpu::Max<f32>(lfYawScaled, 0.0f);
        Vector3 lYawUpDelta = lScreenUp * KF_VELOCITY_BAR_HEIGHT;
        Vector3 lYawDownDelta = lScreenUp * -KF_VELOCITY_BAR_HEIGHT;
        Vector3 lYawBarBL = lYawBase + lYawLeftDelta + lYawDownDelta;
        Vector3 lYawBarBR = lYawBase + lYawRightDelta + lYawDownDelta;
        Vector3 lYawBarTR = lYawBase + lYawRightDelta + lYawUpDelta;
        Vector3 lYawBarTL = lYawBase + lYawLeftDelta + lYawUpDelta;
        lpDisplay->DrawSolidQuad(lYawBarBL, lYawBarBR, lYawBarTR, lYawBarTL, rw::RGBA(0, 255, 0, 255));
        Vector3 lYawBarLineT = lYawBase + lYawUpDelta;
        Vector3 lYawBarLineB = lYawBase + lYawDownDelta;
        lpDisplay->DrawLine(lYawBarLineT, lYawBarLineB, rw::RGBA(255, 255, 255, 255));
        Vector3 lYawTextPos = lYawBase + lYawUpDelta * 2.0f + lScreenRight * -0.1f;   // 0x8200D530
        lpDisplay->DrawText(lYawTextPos, "Yaw", KF_ANGULAR_VEL_TEXT_SIZE, rw::RGBA(0, 255, 0, 255));

        // Roll: DWARF :1490 .. :1508; the rate is the angular velocity projected on the car's zAxis.
        Vector3 lRollBase = lBase + rw::math::vpu::GetVector3_YAxis() * KF_ROLL_HEIGHT_ABOVE_CAR;
        f32 lfRollVel = Dot(lAngularVel, lTransform.zAxis);
        f32 lfRollScaled = lfRollVel * KF_ANGULAR_VELOCITY_SCALAR;
        Vector3 lRollLeftDelta = lScreenRight * rw::math::fpu::Min<f32>(lfRollScaled, 0.0f);
        Vector3 lRollRightDelta = lScreenRight * rw::math::fpu::Max<f32>(lfRollScaled, 0.0f);
        Vector3 lRollUpDelta = lScreenUp * KF_VELOCITY_BAR_HEIGHT;
        Vector3 lRollDownDelta = lScreenUp * -KF_VELOCITY_BAR_HEIGHT;
        Vector3 lRollBarBL = lRollBase + lRollLeftDelta + lRollDownDelta;
        Vector3 lRollBarBR = lRollBase + lRollRightDelta + lRollDownDelta;
        Vector3 lRollBarTR = lRollBase + lRollRightDelta + lRollUpDelta;
        Vector3 lRollBarTL = lRollBase + lRollLeftDelta + lRollUpDelta;
        lpDisplay->DrawSolidQuad(lRollBarBL, lRollBarBR, lRollBarTR, lRollBarTL, rw::RGBA(0, 0, 255, 255));
        Vector3 lRollBarLineT = lRollBase + lRollUpDelta;
        Vector3 lRollBarLineB = lRollBase + lRollDownDelta;
        lpDisplay->DrawLine(lRollBarLineT, lRollBarLineB, rw::RGBA(255, 255, 255, 255));
        Vector3 lRollTextPos = lRollBase + lRollUpDelta * 2.0f + lScreenRight * -0.1f;   // 0x8200D530
        lpDisplay->DrawText(lRollTextPos, "Roll", KF_ANGULAR_VEL_TEXT_SIZE, rw::RGBA(0, 0, 255, 255));
    }

    // ARTIST unnamed 82620A60, vtable slot 820CF98C. The COM group includes
    // two axis draws, all four wheel spheres, and the original Z-test restore.
    void DebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        if (mbRenderCOMPosition)
        {
            lpDisplay->DrawAxis(mpRaceCarPhysics->GetTransform());
            lpDisplay->SetZTestEnable(CgsDev::Debug3DImmediateRender::E_ZTEST_OFF);
            lpDisplay->DrawAxis(mpRaceCarPhysics->GetTransform());
            // DWARF (_compile BrnPhysicsUnity2 RenderWorld): no locals; GetPosition x4 (its Wheel.h:412 tripwire, ARTIST
            // 0x82620BF4 / 0x82620D44 / 0x82620E94 / 0x82620FE4), TransformPoint, GetRadius, operator float, per wheel.
            lpDisplay->DrawSphere(TransformPoint(mpRaceCarPhysics->GetTransform(), mpRaceCarPhysics->GetWheel(eFrontLeftWheel).GetPosition()),
                                  mpRaceCarPhysics->GetWheel(eFrontLeftWheel).GetRadius(), rw::RGBA(255, 255, 255, 255));
            lpDisplay->DrawSphere(TransformPoint(mpRaceCarPhysics->GetTransform(), mpRaceCarPhysics->GetWheel(eFrontRightWheel).GetPosition()),
                                  mpRaceCarPhysics->GetWheel(eFrontRightWheel).GetRadius(), rw::RGBA(255, 255, 255, 255));
            lpDisplay->DrawSphere(TransformPoint(mpRaceCarPhysics->GetTransform(), mpRaceCarPhysics->GetWheel(eRearLeftWheel).GetPosition()),
                                  mpRaceCarPhysics->GetWheel(eRearLeftWheel).GetRadius(), rw::RGBA(255, 255, 255, 255));
            lpDisplay->DrawSphere(TransformPoint(mpRaceCarPhysics->GetTransform(), mpRaceCarPhysics->GetWheel(eRearRightWheel).GetPosition()),
                                  mpRaceCarPhysics->GetWheel(eRearRightWheel).GetRadius(), rw::RGBA(255, 255, 255, 255));
            lpDisplay->SetZTestEnable(CgsDev::Debug3DImmediateRender::E_ZTEST_ON);
        }
        if (mbRenderHandlingBody)
        {
            lpDisplay->DrawBox(-mpRaceCarPhysics->GetHalfExtent(), mpRaceCarPhysics->GetHalfExtent(),
                               mpRaceCarPhysics->GetGraphicsVehicleTransform(), rw::RGBA(255, 255, 255, 255));
        }
        if (mbDrawTractionLines)
            DrawTractionLines(lpDisplay);
        if (mbDrawTractionLineNormals)
            DrawTractionLineNormals(lpDisplay);
        if (mbDrawAboveGroundLineTest)
            DrawAboveGroundLineTest(lpDisplay);
        if (mbDrawLastWallTriangle)
            DrawLastWallTriangle(lpDisplay);
        if (mbDrawAngularVelocity)
            DrawAngularVelocity(lpDisplay);
        if (mbDrawSuspensionForces)
            DrawSuspensionForces(lpDisplay);
    }

    // ARTIST 825D9BE8: the four-wheel contact/force display. The stack
    // DebugInterface keeps the original manager lock for the entire draw.
    // DWARF B5PhysicsHandlingDebugComponent.cpp:1058 lLineStart, :1059 lLineEnd, :1060 lColour, :1061-:1064 the four
    // colours, :1065 liWheelIndex, :1066 liAxle, :1067 lfPosX, :1068 lfPosY, :1069 lDebugInterface, :1070 lMetrics,
    // :1077 / :1078 the two wheel directions (ARTIST inlines Inverse + TransformVector for each), :1080 lTireAttribs,
    // :1109 lfValue. Wheel::GetTireAttribs and the four force accessors (Wheel.h:421 / :442-:451) are not declared in
    // the tree header, so the members they return are read directly.
    void DebugComponent::RenderTireFrictions(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        Vector2 lLineStart;
        Vector2 lLineEnd;
        rw::RGBA lColour;
        rw::RGBA lColourRed(255, 0, 0, 255);
        rw::RGBA lColourGreen(0, 255, 0, 255);
        rw::RGBA lColourBlue(0, 0, 255, 255);
        rw::RGBA lColourBlack(0, 0, 0, 255);
        s32 liWheelIndex;
        s32 liAxle;
        f32 lfPosX;
        f32 lfPosY;
        CgsDev::DebugInterface lDebugInterface;
        const CgsDev::DebugUI::Metrics lMetrics = lDebugInterface.GetUI().GetMetrics();
        for (liWheelIndex = 0; liWheelIndex < 4; ++liWheelIndex)
        {
            Vector3 lWheelLongDirection =
                TransformVector(Inverse(mpRaceCarPhysics->GetTransform()), mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheelIndex)).mWheelLongDirection);
            Vector3 lWheelLatDirection =
                TransformVector(Inverse(mpRaceCarPhysics->GetTransform()), mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheelIndex)).mWheelLatDirection);
            CGS_ASSERT_AT(mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheelIndex)).mpTireAttribs != 0, "mpTireAttribs != NULL", CGS_ARTIST_WHEEL_H_FILE, 549);
            const Wheel::TireAttribs& lTireAttribs = *mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheelIndex)).mpTireAttribs;
            if (mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheelIndex)).mRoadContact.mbIsOnGround)
            {
                if (mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheelIndex)).mbBrokenAdhesiveLimit)
                    lColour = lColourRed;
                else
                    lColour = lColourGreen;
            }
            else
                lColour = lColourBlue;
            liAxle = liWheelIndex >> 1;
            lfPosX = (liWheelIndex & 1) ? lMetrics.mfScreenWidth * 0.5f - 100.0f : lMetrics.mfScreenWidth * 0.5f + 100.0f;   // 100.0 0x820049E0
            lfPosY = static_cast<f32>(liAxle) * 250.0f + ((lMetrics.mfScreenHeight - lMetrics.mfScreenBorderBottom) - 450.0f);   // 250.0 0x82004A24, 450.0 0x8203869C
            lpDisplay->DrawBox(lfPosX - 5.0f, lfPosY - 15.0f, lfPosX + 5.0f, lfPosY + 15.0f, lColour);   // 5.0 0x8200426C, 15.0 0x820047C4
            lLineStart = Vector2(lfPosX, lfPosY);
            f32 lfValue = mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheelIndex)).mForceVariables.GetX().GetFloat() * 0.0001f;   // 0.0001 0x82002540
            lLineEnd = lLineStart + Vector2(lWheelLongDirection.X() * -30.0f * lfValue,   // -30.0 0x820951A8
                                            lWheelLongDirection.Z() * -30.0f * lfValue);   // -30.0 0x820951A8
            lpDisplay->DrawLine(lLineStart, lLineEnd, lColourBlack);
            lfValue = (lTireAttribs.GetStaticFrictionCo().GetFloat() *
                       (mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheelIndex)).GetMassOnWheel() * 9.81f + mpRaceCarPhysics->GetDownForce()).GetFloat()) * 0.0001f;   // 9.81 0x8208F83C, 0.0001 0x82002540
            lpDisplay->DrawCircle(lLineStart, lfValue * 30.0f, 64, lColourBlue);   // 30.0 0x82004F5C
            lfValue = lTireAttribs.GetAdhesiveLimit().GetFloat() * 0.0001f;   // 0.0001 0x82002540
            lpDisplay->DrawCircle(lLineStart, lfValue * 30.0f, 64, lColourRed);   // 30.0 0x82004F5C
            lfValue = mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheelIndex)).mForceVariables.GetY().GetFloat() * 0.0001f;   // 0.0001 0x82002540
            lLineEnd = lLineStart + Vector2(lWheelLatDirection.X() * -30.0f * lfValue,   // -30.0 0x820951A8
                                            lWheelLatDirection.Z() * -30.0f * lfValue);   // -30.0 0x820951A8
            lpDisplay->DrawLine(lLineStart, lLineEnd, lColourBlack);
            if (mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheelIndex)).mbBrokenAdhesiveLimit)
            {
                lfValue = mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheelIndex)).mForceVariables.GetZ().GetFloat() * 0.0001f;   // 0.0001 0x82002540
                lLineEnd = lLineStart + Vector2(lWheelLongDirection.X() * -30.0f * lfValue,   // -30.0 0x820951A8
                                                lWheelLongDirection.Z() * -30.0f * lfValue);   // -30.0 0x820951A8
                lpDisplay->DrawLine(lLineStart, lLineEnd, lColourRed);
                lfValue = mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheelIndex)).mForceVariables.GetW().GetFloat() * 0.0001f;   // 0.0001 0x82002540
                lLineEnd = lLineStart + Vector2(lWheelLatDirection.X() * -30.0f * lfValue,   // -30.0 0x820951A8
                                                lWheelLatDirection.Z() * -30.0f * lfValue);   // -30.0 0x820951A8
                lpDisplay->DrawLine(lLineStart, lLineEnd, lColourRed);
            }
        }
    }

    // ARTIST 82603268: only an upward gear transition closes the previous
    // row and records outgoing speed/RPM. Downward transitions change the
    // current row and may reset its time, without filling the downshift fields.
    // DWARF B5PhysicsHandlingDebugComponent.cpp:938 liNextGear / :939 liPrevGear (the rows are indexed at every use,
    // there is no row reference), :985 KU_STRING_BUFFER_SIZE, :986 KF_TEXT_SIZE, :988 lacStringBuffer, :989 lOutputStream,
    // :990 lTextVec, :992 KF_LINE_HEIGHT, :995 luGearIndex. VehiclePhysics::GetGear / GetRPM (VehiclePhysics.h:1099/:1102)
    // are not declared in the tree header, so the Engine's own accessors stand in for them.
    void DebugComponent::UpdateAndRenderGearStats(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        s32 liNextGear = mpRaceCarPhysics->mEngine.GetGear();
        s32 liPrevGear = miCurrentGear;
        if (liNextGear != liPrevGear)
        {
            if (liNextGear > liPrevGear)
            {
                if (!mGearStats[liPrevGear].mbDoneUpdating)
                {
                    mGearStats[liPrevGear].mfSpeedOutOfGearGoingUp = mpRaceCarPhysics->GetSpeedMPH().GetFloat();
                    mGearStats[liPrevGear].mfRpmWhenChangedOutGoingUp = mfLastFrameRpm;
                    mGearStats[liPrevGear].mbDoneUpdating = true;
                }
                if (!mGearStats[liNextGear].mbDoneUpdating)
                    mGearStats[liNextGear].mfRpmWhenChangedInGoingUp = mpRaceCarPhysics->mEngine.GetRPM().GetFloat();
            }
            miCurrentGear = liNextGear;
            if (!mGearStats[liNextGear].mbDoneUpdating)
                mGearStats[liNextGear].mfTimeInGear = 0.0f;
        }
        mfLastFrameRpm = mpRaceCarPhysics->mEngine.GetRPM().GetFloat();

        const u32 KU_STRING_BUFFER_SIZE = 2000;
        const f32 KF_TEXT_SIZE = 15.0f;   // 0x820047C4
        char lacStringBuffer[KU_STRING_BUFFER_SIZE];
        CgsDev::StrStream lOutputStream(lacStringBuffer, KU_STRING_BUFFER_SIZE);
        Vector2 lTextVec;
        lTextVec.Set(50.0f, 50.0f);   // 50.0 0x820138DC
        const f32 KF_LINE_HEIGHT = 18.0f;   // 0x8208F9DC
        for (u32 luGearIndex = 0; luGearIndex < 6; ++luGearIndex)
        {
            if (luGearIndex == 0)
            {
                lOutputStream << "Reverse: \t";
                CGS_ASSERT_AT(strlen(lOutputStream.GetBuffer()) < KU_STRING_BUFFER_SIZE,
                              "strlen( lOutputStream.GetBuffer() ) < KU_STRING_BUFFER_SIZE", CGS_ARTIST_B5PHYSICSHANDLINGDEBUGCOMPONENT_FILE, 1002);
                lTextVec.SetY(lTextVec.Y() + KF_LINE_HEIGHT);
                lpDisplay->DrawText(lOutputStream.GetBuffer(), lTextVec.X(), lTextVec.Y(), KF_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));
                lOutputStream.Reset();
            }
            else
            {
                lOutputStream << "Gear " << luGearIndex << ": \t";
                CGS_ASSERT_AT(strlen(lOutputStream.GetBuffer()) < KU_STRING_BUFFER_SIZE,
                              "strlen( lOutputStream.GetBuffer() ) < KU_STRING_BUFFER_SIZE", CGS_ARTIST_B5PHYSICSHANDLINGDEBUGCOMPONENT_FILE, 1010);
                lTextVec.SetY(lTextVec.Y() + KF_LINE_HEIGHT);
                lpDisplay->DrawText(lOutputStream.GetBuffer(), lTextVec.X(), lTextVec.Y(), KF_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));
                lOutputStream.Reset();
            }
            lOutputStream << "Time in gear: " << mGearStats[luGearIndex].mfTimeInGear;
            CGS_ASSERT_AT(strlen(lOutputStream.GetBuffer()) < KU_STRING_BUFFER_SIZE,
                          "strlen( lOutputStream.GetBuffer() ) < KU_STRING_BUFFER_SIZE", CGS_ARTIST_B5PHYSICSHANDLINGDEBUGCOMPONENT_FILE, 1018);
            lTextVec.SetY(lTextVec.Y() + KF_LINE_HEIGHT);
            lpDisplay->DrawText(lOutputStream.GetBuffer(), lTextVec.X(), lTextVec.Y(), KF_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));
            lOutputStream.Reset();
            lOutputStream << "\t\t\tSpeed when changing up: " << mGearStats[luGearIndex].mfSpeedOutOfGearGoingUp;
            CGS_ASSERT_AT(strlen(lOutputStream.GetBuffer()) < KU_STRING_BUFFER_SIZE,
                          "strlen( lOutputStream.GetBuffer() ) < KU_STRING_BUFFER_SIZE", CGS_ARTIST_B5PHYSICSHANDLINGDEBUGCOMPONENT_FILE, 1024);
            lTextVec.SetY(lTextVec.Y() + KF_LINE_HEIGHT);
            lpDisplay->DrawText(lOutputStream.GetBuffer(), lTextVec.X(), lTextVec.Y(), KF_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));
            lOutputStream.Reset();
            lOutputStream << "\t\t\tRpm when changed in: " << mGearStats[luGearIndex].mfRpmWhenChangedInGoingUp;
            CGS_ASSERT_AT(strlen(lOutputStream.GetBuffer()) < KU_STRING_BUFFER_SIZE,
                          "strlen( lOutputStream.GetBuffer() ) < KU_STRING_BUFFER_SIZE", CGS_ARTIST_B5PHYSICSHANDLINGDEBUGCOMPONENT_FILE, 1030);
            lTextVec.SetY(lTextVec.Y() + KF_LINE_HEIGHT);
            lpDisplay->DrawText(lOutputStream.GetBuffer(), lTextVec.X(), lTextVec.Y(), KF_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));
            lOutputStream.Reset();
            lOutputStream << "\t\t\tRpm when changed out: " << mGearStats[luGearIndex].mfRpmWhenChangedOutGoingUp;
            CGS_ASSERT_AT(strlen(lOutputStream.GetBuffer()) < KU_STRING_BUFFER_SIZE,
                          "strlen( lOutputStream.GetBuffer() ) < KU_STRING_BUFFER_SIZE", CGS_ARTIST_B5PHYSICSHANDLINGDEBUGCOMPONENT_FILE, 1036);
            lTextVec.SetY(lTextVec.Y() + KF_LINE_HEIGHT);
            lpDisplay->DrawText(lOutputStream.GetBuffer(), lTextVec.X(), lTextVec.Y(), KF_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));
            lOutputStream.Reset();
        }
        lOutputStream << "Rpm: " << mfLastFrameRpm;
        CGS_ASSERT_AT(strlen(lOutputStream.GetBuffer()) < KU_STRING_BUFFER_SIZE,
                      "strlen( lOutputStream.GetBuffer() ) < KU_STRING_BUFFER_SIZE", CGS_ARTIST_B5PHYSICSHANDLINGDEBUGCOMPONENT_FILE, 1042);
        lTextVec.SetY(lTextVec.Y() + KF_LINE_HEIGHT);
        lpDisplay->DrawText(lOutputStream.GetBuffer(), lTextVec.X(), lTextVec.Y(), KF_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));
        lOutputStream.Reset();
    }

    // ARTIST 82621190, vtable slot 820CF990: all three HUD toggle readers.
    void DebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        if (mbOutputGearStats)
            UpdateAndRenderGearStats(lpDisplay);
        if (mbOutputDeformationStats)
            RenderDeformationStats(lpDisplay);
        if (mbShowTireFrictions)
            RenderTireFrictions(lpDisplay);
    }

    // ARTIST 82621208: a piecewise-linear curve through zero, peak and floor,
    // followed by the floor plateau. The axes and every tick remain separate.
    void GripCurveDebugGraph::Render(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        // DWARF's locals: lAxisTopLeft (:1930), lAxisOrigin (:1931), lAxisBottomRight (:1932). ARTIST guards a function-local
        // static for the blue curve colour (0x826212B8, dword_82FBA2A4) and reads the tyre curve again for every label.
        Vector2 lAxisTopLeft = GetPointOnGraph(0.0f, mAxisRanges.GetY());
        Vector2 lAxisOrigin = GetPointOnGraph(0.0f, 0.0f);
        Vector2 lAxisBottomRight = GetPointOnGraph(mAxisRanges.GetX(), 0.0f);
        lpDisplay->DrawLine(lAxisTopLeft, lAxisOrigin, rw::RGBA(0, 0, 0, 255));
        lpDisplay->DrawLine(lAxisOrigin, lAxisBottomRight, rw::RGBA(0, 0, 0, 255));

        static const CgsDev::RGBA lCurveColour(0, 0, 255, 255);
        Vector2 lPeak = GetPointOnGraph(mpGripCurve->GetPeakSlipRatio(), mpGripCurve->GetPeakCoefficient());
        Vector2 lFloor = GetPointOnGraph(mpGripCurve->GetFloorSlipRatio(), mpGripCurve->GetFallCoefficient());
        Vector2 lEnd = GetPointOnGraph(mAxisRanges.GetX(), mpGripCurve->GetFallCoefficient());
        lpDisplay->DrawLine(lAxisOrigin, lPeak, lCurveColour);
        lpDisplay->DrawLine(lPeak, lFloor, lCurveColour);
        lpDisplay->DrawLine(lFloor, lEnd, lCurveColour);

        PlotSlipRatioLabel(lpDisplay, mAxisRanges.GetX(), rw::RGBA(0, 0, 0, 255));
        PlotCoefficientLabel(lpDisplay, mAxisRanges.GetY(), rw::RGBA(0, 0, 0, 255));
        PlotSlipRatioLabel(lpDisplay, mpGripCurve->GetPeakSlipRatio(), rw::RGBA(0, 0, 0, 255));
        PlotSlipRatioLabel(lpDisplay, mpGripCurve->GetFloorSlipRatio(), rw::RGBA(0, 0, 0, 255));
        PlotCoefficientLabel(lpDisplay, mpGripCurve->GetPeakCoefficient(), rw::RGBA(0, 0, 0, 255));
        PlotCoefficientLabel(lpDisplay, mpGripCurve->GetFallCoefficient(), rw::RGBA(0, 0, 0, 255));
    }

    // ARTIST 82603B28 (raw-image asm; export hole), DWARF h:185.
    void GripCurveDebugGraph::PlotCoefficientLabel(CgsDev::Debug2DImmediateRender* lpDisplay,
                                                   f32 lfCoefficient, CgsDev::RGBA lColour)
    {
        lfCoefficient = ClampGripLabel(lfCoefficient, mAxisRanges.mV.y);
        char lacLabelText[16];
        CgsCore::SPrintf(lacLabelText, 16, "%4.1f", static_cast<double>(lfCoefficient));
        // DWARF's locals are lacLabelText (:1990) and lTextPos (:1994). The literals are ARTIST's: tick half-length 3.0
        // (0x82004270), label offsets 36.0 (0x82093AB4) / 9.0 (0x82004EF8), text size 18.0 (0x8208F9DC).
        Vector2 lTextPos = GetPointOnGraph(0.0f, lfCoefficient);
        lpDisplay->DrawLine(lTextPos - Vector2(3.0f, 0.0f), lTextPos + Vector2(3.0f, 0.0f), rw::RGBA(0, 0, 0, 255));
        lTextPos.GetX() -= 36.0f;
        lTextPos.GetY() -= 9.0f;   // 0x82004EF8
        lpDisplay->DrawText(lacLabelText, lTextPos.GetX(), lTextPos.GetY(), KF_GRIP_CURVE_GRAPH_TEXT_SIZE, lColour);
    }

    // ARTIST 82603CA8, DWARF h:192. Tick colour is always the axis colour;
    // only the text receives the caller's wheel/curve colour.
    void GripCurveDebugGraph::PlotSlipRatioLabel(CgsDev::Debug2DImmediateRender* lpDisplay,
                                                 f32 lfSlipRatio, CgsDev::RGBA lColour)
    {
        lfSlipRatio = ClampGripLabel(lfSlipRatio, mAxisRanges.mV.x);
        char lacLabelText[16];
        CgsCore::SPrintf(lacLabelText, 16, "%4.1f", static_cast<double>(lfSlipRatio));
        // DWARF's locals are lacLabelText (:2034) and lTextPos (:2038). Literals: tick half-length 3.0 (0x82004270),
        // label offsets 18.0 (0x8208F9DC) / 9.0 (0x82004EF8), text size 18.0 (0x8208F9DC).
        Vector2 lTextPos = GetPointOnGraph(lfSlipRatio, 0.0f);
        lpDisplay->DrawLine(lTextPos - Vector2(0.0f, 3.0f), lTextPos + Vector2(0.0f, 3.0f), rw::RGBA(0, 0, 0, 255));
        lTextPos.GetX() -= KF_GRIP_CURVE_GRAPH_TEXT_SIZE;
        lTextPos.GetY() += 9.0f;   // 0x82004EF8
        lpDisplay->DrawText(lacLabelText, lTextPos.GetX(), lTextPos.GetY(), KF_GRIP_CURVE_GRAPH_TEXT_SIZE, lColour);
    }

    // ARTIST 82603E20: evaluate the actual curve at the clamped absolute
    // slip, then draw its sample circle and both coordinate labels.
    void GripCurveDebugGraph::PlotCurrentValue(CgsDev::Debug2DImmediateRender* lp2dRender,
                                              f32 lfSlipRatio, CgsDev::RGBA lColour)
    {
        // DWARF's locals are lfCoefficient (:2079) and lPointOnGraph (:2082); the slip ratio reaches GetCoefficient as a
        // VecFloat built from the scalar (ARTIST 0x82603E6C..0x82603E74: stfs, lvewx, vspltw), and GetPointOnGraph's
        // Vector2 is kept in the local the debug circle then reads (0x82603E88 sret, 0x82603EA8 lvx128).
        lfSlipRatio = ClampGripLabel(std::fabs(lfSlipRatio), mAxisRanges.mV.x);
        f32 lfCoefficient = mpGripCurve->GetCoefficient(VecFloat(lfSlipRatio)).GetFloat();
        Vector2 lPointOnGraph = GetPointOnGraph(lfSlipRatio, lfCoefficient);
        // The radius 5.0f is the literal at 0x8200426C (`lfs f1, 0x426c(r11)` at 0x82603EB0).
        lp2dRender->DrawCircle(lPointOnGraph, 5.0f, 8, lColour);
        PlotCoefficientLabel(lp2dRender, lfCoefficient, lColour);
        PlotSlipRatioLabel(lp2dRender, lfSlipRatio, lColour);
    }

    // ---- layout gate ---------------------------------------------------------------------------
    //
    // Native Xbox layout: retain every offset and width gate below against
    // the original 32-bit object; no host pointer-widening adjustment applies.
    void DebugComponent::_AssertLayout()
    {
        typedef DebugComponent D;

        // The 12-byte base is rounded to 0x10 by the road-contact array.
        const std::ptrdiff_t KD_AFTER_BASE = 0;
        CGS_STATIC_ASSERT((offsetof(D, maRoadContacts) == 0x010 + KD_AFTER_BASE), "maRoadContacts");

        // Step 2: nothing widens across the road-contact mirror -- RoadContact is 0x30 on both
        // sides (two 16-byte vectors, a float, a collision tag and four flag bytes).
        CGS_STATIC_ASSERT((sizeof(Wheel::RoadContact) == 0x30), "RoadContact is width-identical");
        CGS_STATIC_ASSERT((offsetof(D, mFrontWheelsGripCurveWindow) == 0x0D0 + KD_AFTER_BASE),
                      "mFrontWheelsGripCurveWindow");

        // Each native grip-curve window occupies 0xC0 bytes.
        const std::ptrdiff_t KD_WINDOW_STEP = 0;
        const std::ptrdiff_t KD_AFTER_WINDOWS = KD_AFTER_BASE + 2 * KD_WINDOW_STEP;
        CGS_STATIC_ASSERT((offsetof(D, mRearWheelsGripCurveWindow) == 0x190 + KD_AFTER_BASE + KD_WINDOW_STEP),
                      "mRearWheelsGripCurveWindow");
        CGS_STATIC_ASSERT((offsetof(D, mpRaceCarPhysics) == 0x250 + KD_AFTER_WINDOWS), "mpRaceCarPhysics");

        // The car pointer and following fields retain their native offsets.
        const std::ptrdiff_t KD_AFTER_CAR_POINTER = KD_AFTER_WINDOWS;
        CGS_STATIC_ASSERT((offsetof(D, mafInertia)     == 0x254 + KD_AFTER_CAR_POINTER), "mafInertia");
        CGS_STATIC_ASSERT((offsetof(D, miCurrentGear)  == 0x260 + KD_AFTER_CAR_POINTER), "miCurrentGear");
        CGS_STATIC_ASSERT((offsetof(D, mfLastFrameRpm) == 0x264 + KD_AFTER_CAR_POINTER), "mfLastFrameRpm");

        CGS_STATIC_ASSERT((sizeof(GearStats) == 28), "GearStats is width-identical (six floats + a flag)");
        CGS_STATIC_ASSERT((offsetof(D, mGearStats) == 0x268 + KD_AFTER_CAR_POINTER), "mGearStats");
        CGS_STATIC_ASSERT((offsetof(D, mfSpeedMPH) == 0x310 + KD_AFTER_CAR_POINTER),
                      "mfSpeedMPH -- and therefore that the six gear rows close on it");

        CGS_STATIC_ASSERT((offsetof(D, mafHackComOffset)  == 0x314 + KD_AFTER_CAR_POINTER), "mafHackComOffset");
        CGS_STATIC_ASSERT((offsetof(D, mfHackCrashExtraPitchVelocity)  == 0x320 + KD_AFTER_CAR_POINTER), "mfHackCrashExtraPitchVelocity");
        CGS_STATIC_ASSERT((offsetof(D, mfHackCrashExtraYawVelocity)    == 0x324 + KD_AFTER_CAR_POINTER), "mfHackCrashExtraYawVelocity");
        CGS_STATIC_ASSERT((offsetof(D, mfHackCrashExtraRollVelocity)   == 0x328 + KD_AFTER_CAR_POINTER), "mfHackCrashExtraRollVelocity");
        CGS_STATIC_ASSERT((offsetof(D, mfHackCrashExtraLinearVelocity) == 0x32C + KD_AFTER_CAR_POINTER), "mfHackCrashExtraLinearVelocity");
        CGS_STATIC_ASSERT((offsetof(D, mfRPM)                      == 0x330 + KD_AFTER_CAR_POINTER), "mfRPM");
        CGS_STATIC_ASSERT((offsetof(D, mfEngineDrive)              == 0x334 + KD_AFTER_CAR_POINTER), "mfEngineDrive");
        CGS_STATIC_ASSERT((offsetof(D, mfReactionTorque)           == 0x338 + KD_AFTER_CAR_POINTER), "mfReactionTorque");
        CGS_STATIC_ASSERT((offsetof(D, mfFlyWheelAngularVelocity)  == 0x33C + KD_AFTER_CAR_POINTER), "mfFlyWheelAngularVelocity");
        CGS_STATIC_ASSERT((offsetof(D, mfClutchDelay)              == 0x340 + KD_AFTER_CAR_POINTER), "mfClutchDelay");
        CGS_STATIC_ASSERT((offsetof(D, mfClutchFactor)             == 0x344 + KD_AFTER_CAR_POINTER), "mfClutchFactor");

        // The wall triangle is aligned to 16 bytes.
        const std::ptrdiff_t KD_AFTER_TRIANGLE_ALIGN = KD_AFTER_WINDOWS;
        CGS_STATIC_ASSERT((sizeof(CgsGeometric::Triangle4::AOSTriangle) == 0x50),
                      "AOSTriangle is width-identical (four vectors + three floats, 16-aligned)");
        CGS_STATIC_ASSERT((offsetof(D, mLastWallTriangle) == 0x350 + KD_AFTER_TRIANGLE_ALIGN), "mLastWallTriangle");

        // The fourteen toggles are one contiguous run; asserting both ends pins all of them,
        // because a bool array has no padding to hide a missing or extra member in.
        CGS_STATIC_ASSERT((offsetof(D, mbRenderCOMPosition) == 0x3A0 + KD_AFTER_TRIANGLE_ALIGN), "mbRenderCOMPosition");
        CGS_STATIC_ASSERT((offsetof(D, mbStoredPhysics)     == 0x3AD + KD_AFTER_TRIANGLE_ALIGN), "mbStoredPhysics");

        CGS_STATIC_ASSERT((offsetof(D, maSuspensionForces)        == 0x3B0 + KD_AFTER_TRIANGLE_ALIGN), "maSuspensionForces");
        CGS_STATIC_ASSERT((offsetof(D, mabSuspensionForceApplied) == 0x3F0 + KD_AFTER_TRIANGLE_ALIGN), "mabSuspensionForceApplied");
        CGS_STATIC_ASSERT((offsetof(D, mfDownForceY)              == 0x3F4 + KD_AFTER_TRIANGLE_ALIGN), "mfDownForceY");

        // The native object closes at 1024 bytes.
        CGS_STATIC_ASSERT((sizeof(D) == 1024 + KD_AFTER_TRIANGLE_ALIGN),
                      "the recovered class closes on the console's 1024-byte object -- this is the "
                      "number VehicleManager's drift term is derived from");
    }

    // BrnPhysics::Vehicle::GearStats::Reset
    //   One gear row back to open and empty: six floats and the row's closed flag.
    void GearStats::Reset()
    {
        mfTimeInGear                 = 0.0f;
        mfSpeedOutOfGearGoingUp      = 0.0f;
        mfSpeedOutOfGearGoingDown    = 0.0f;
        mfRpmWhenChangedOutGoingUp   = 0.0f;
        mfRpmWhenChangedOutGoingDown = 0.0f;
        mfRpmWhenChangedInGoingUp    = 0.0f;
        mbDoneUpdating               = false;
    }

    // BrnPhysics::Vehicle::DebugComponent::ResetGearStats
    //   Clear all six gear rows. The debug menu registers this as an action callback with the
    //   component as its user data, which is why it is static and takes a void*: Update accumulates
    //   the timestep into the row miCurrentGear names until the gear-stat report closes it, and
    //   this puts every row back to open and empty.
    void DebugComponent::ResetGearStats(void* lpComponent)
    {
        DebugComponent* lpThis = static_cast<DebugComponent*>(lpComponent);

        for (u32 luGear = 0; luGear < 6u; ++luGear)
        {
            lpThis->mGearStats[luGear].Reset();
        }
    }

    // BrnPhysics::Vehicle::DebugComponent::Construct
    //   The per-car two-phase init VehicleManager::PrepareData runs once per car. It records the
    //   car this component samples, seats the two grip-curve windows, and clears everything the
    //   component accumulates or draws. The console schedules these independent stores across the
    //   whole object; they are grouped here by what they belong to, in console order.
    //
    //   The console issues one further call on `this` right after the assert. That call lands on a
    //   body which is a bare return, and identical bodies are folded together, so the symbol it
    //   carries belongs to an unrelated class. It stores nothing, so it has no statement -- in
    //   particular it does NOT set a vptr; the vptr comes from the constructor, as it does here.
    //
    //   NOT written, on the console or here: the gear cursor, the speed mirror, the inertia
    //   triple, the COM-offset triple and the engine-report block. All of them start zeroed (the
    //   manager lives in static storage on both sides) and their writers are elsewhere.
    void DebugComponent::Construct(RaceCarPhysics* lpRaceCarPhysics)
    {
        CGS_ASSERT_AT(lpRaceCarPhysics != 0, "lpRaceCarPhysics != NULL", CGS_ARTIST_B5PHYSICSHANDLINGDEBUGCOMPONENT_FILE, 52);

        CgsDev::DebugComponent::Construct();

        mpRaceCarPhysics = lpRaceCarPhysics;
        mfLastFrameRpm   = 0.0f;

        mLastWallTriangle.mNormal.SetZero();
        mLastWallTriangle.mVertex0.SetZero();
        mLastWallTriangle.mVertex1.SetZero();
        mLastWallTriangle.mVertex2.SetZero();
        mLastWallTriangle.mfEdgeCosine0 = 0.0f;
        mLastWallTriangle.mfEdgeCosine1 = 0.0f;
        mLastWallTriangle.mfEdgeCosine2 = 0.0f;

        mbRenderCOMPosition           = false;
        mbRenderHandlingBody          = false;
        mbDrawTractionLines           = false;
        mbDrawTractionLineNormals     = false;
        mbDrawAboveGroundLineTest     = false;
        mbDrawLastWallTriangle        = false;
        mbOutputDeformationStats      = false;
        mbOutputGearStats             = false;
        mbShowTireFrictions           = false;
        mbStoredPhysics               = false;
        mbRenderFrontWheelsGripCurves = false;
        mbRenderRearWheelsGripCurves  = false;

        mFrontWheelsGripCurveWindow.Construct();
        mRearWheelsGripCurveWindow.Construct();

        // DWARF places liGear (:54) and the GearStats::Reset call in Construct itself (ResetGearStats has its own luIndex :1165).
        for (s32 liGear = 0; liGear < 6; ++liGear)
        {
            mGearStats[liGear].Reset();
        }

        mfHackCrashExtraPitchVelocity  = 0.0f;
        mbDrawAngularVelocity          = false;
        mfHackCrashExtraYawVelocity    = 0.0f;
        mfHackCrashExtraRollVelocity   = 0.0f;
        mbDrawSuspensionForces         = false;
        mfHackCrashExtraLinearVelocity = 0.0f;

        // One console loop, two cursors: the per-wheel suspension force and its applied flag.
        for (u8 lu8Wheel = 0; lu8Wheel < eNumDrivenWheels; ++lu8Wheel)
        {
            maSuspensionForces[lu8Wheel].SetZero();
            mabSuspensionForceApplied[lu8Wheel] = false;
        }

        mfDownForceY = 0.0f;
    }

    // BrnPhysics::Vehicle::DebugComponent::GetName
    //   lis r11,aHandling@ha ; addi r3,r11,aHandling@l "Handling" ; blr
    const char* DebugComponent::GetName() const
    {
        return "Handling";
    }

    // BrnPhysics::Vehicle::DebugComponent::GetPath
    //   lis r11,aPhysics@ha ; addi r3,r11,aPhysics@l "Physics" ; blr
    const char* DebugComponent::GetPath() const
    {
        return "Physics";
    }

    // BrnPhysics::Vehicle::DebugComponent::OnActivate @0x82620730.
    // The member addresses and menu order follow the ARTIST body. The raw gap operands in that
    // export resolve to the named VehiclePhysics lanes and component members below.
    void DebugComponent::OnActivate()
    {
        RegisterVariable(&mbDrawSuspensionForces, "Suspension..", "Draw suspension forces");
        RegisterVariable(&mpRaceCarPhysics->mbHasAir, "Suspension..", "Has air");
        RegisterVariable(&mfDownForceY, "Suspension..", "DownForce");
        SetReadOnly(&mpRaceCarPhysics->mbHasAir, true);
        SetReadOnly(&mfDownForceY, true);

        RegisterVariable(&mbRenderCOMPosition, "Rendering..", "Render COM");
        RegisterVariable(&mbRenderHandlingBody, "Rendering..", "Render Handling Body");
        RegisterVariable(&mbDrawTractionLines, "Rendering..", "Render traction lines");
        RegisterVariable(&mbDrawTractionLineNormals, "Rendering..", "Render traction line normals");
        RegisterVariable(&mbDrawAboveGroundLineTest, "Rendering..", "Render above ground test");
        RegisterVariable(&mbDrawLastWallTriangle, "Rendering..", "Render last wall triangle");
        RegisterVariable(&mbDrawAngularVelocity, "Rendering..", "Draw angular velocity");

        RegisterVariable(&mbShowTireFrictions, "", "Show & Hide Tire Frictions");
        RegisterVariable(&mbOutputGearStats, "", "Output gear stats");
        RegisterFunction(&ResetGearStats, this, "Reset gear stats");
        RegisterVariable(&mbOutputDeformationStats, "", "Output deformation stats");

        RegisterVariable(&mafInertia[0], "", "Inertia X");
        RegisterVariable(&mafInertia[1], "", "Inertia Y");
        RegisterVariable(&mafInertia[2], "", "Inertia Z");
        RegisterVariable(&mfSpeedMPH, "", "Speed MPH");

        RegisterVariable(&mpRaceCarPhysics->mvSpare_MaintainedSpeed_NeutralControlTime_DriftScale.GetVector().w,
                         "", "Drift Scale");
        RegisterVariable(
            &mpRaceCarPhysics->mvLatDriftForceFactor_DriftPushTime_MaxSteeringAngle_CurrentDriftAngle.GetVector().w,
            "", "Drift Angle");
        RegisterVariable(
            &mpRaceCarPhysics->mvSideForceMag_TimeBoosting_TimeSinceLastBoostKick_CurrentBoostKickTime.GetVector().x,
            "", "Side Force Mag");
        RegisterVariable(&mpRaceCarPhysics->mvSteeringAngle_Steering_PrevSteering_DriftGasLetOffAmount.GetVector().x,
                         "", "Steering Angle");
        RegisterVariable(
            &mpRaceCarPhysics->mvTimeToReachTargetDriftSlipRecip_StartSlip_TimeDrifting_BrakeScale.GetVector().w,
            "", "Brake Scale");
        RegisterVariable(&mpRaceCarPhysics->mvSpare_MaintainedSpeed_NeutralControlTime_DriftScale.GetVector().y,
                         "", "Maintained Speed");
        RegisterVariable(
            &mpRaceCarPhysics->mvPropSpeedMaintainAlongZ_PropSpeedMaintainAlongVel_TimeSinceLastRaceCarContact_SolvePenetrationWeightFactor.GetVector().x,
            "", "Maintain Z");
        RegisterVariable(
            &mpRaceCarPhysics->mvPropSpeedMaintainAlongZ_PropSpeedMaintainAlongVel_TimeSinceLastRaceCarContact_SolvePenetrationWeightFactor.GetVector().y,
            "", "Maintain Vel");
        SetStep(
            &mpRaceCarPhysics->mvPropSpeedMaintainAlongZ_PropSpeedMaintainAlongVel_TimeSinceLastRaceCarContact_SolvePenetrationWeightFactor.GetVector().x,
            0.0099999998f);
        SetStep(
            &mpRaceCarPhysics->mvPropSpeedMaintainAlongZ_PropSpeedMaintainAlongVel_TimeSinceLastRaceCarContact_SolvePenetrationWeightFactor.GetVector().y,
            0.0099999998f);

        InitWindows();
    }

    // BrnPhysics::Vehicle::DebugComponent::InitWindows @0x82603128.
    // The default overload files the two toggles under this component's "Physics" path. The
    // windows bind to the same four maWheels slots the original uses at +0x130/+0x210/+0x2F0/+0x3D0.
    void DebugComponent::InitWindows()
    {
        const char* lpacFrontWheels = "Front wheel grip curves";
        const char* lpacRearWheels = "Rear wheel grip curves";
        RegisterVariable(&mbRenderFrontWheelsGripCurves, lpacFrontWheels);
        RegisterVariable(&mbRenderRearWheelsGripCurves, lpacRearWheels);

        mFrontWheelsGripCurveWindow.Prepare(mpRaceCarPhysics->SimpleVehiclePhysics::GetWheel(eFrontLeftWheel),
                                            mpRaceCarPhysics->SimpleVehiclePhysics::GetWheel(eFrontRightWheel),
                                            lpacFrontWheels);
        mRearWheelsGripCurveWindow.Prepare(mpRaceCarPhysics->SimpleVehiclePhysics::GetWheel(eRearLeftWheel),
                                           mpRaceCarPhysics->SimpleVehiclePhysics::GetWheel(eRearRightWheel),
                                           lpacRearWheels);
    }

    // BrnPhysics::Vehicle::DebugComponent::SetLastWallTriangle
    //   Record the collision triangle of the last wall the car scraped (for the
    //   DrawLastWallTriangle debug overlay). The console asserts lpTriangle != NULL then copies the
    //   whole 80-byte AOSTriangle, which is exactly the member assign.
    void DebugComponent::SetLastWallTriangle(const CgsGeometric::Triangle4::AOSTriangle* lpTriangle)
    {
        CGS_ASSERT_AT(lpTriangle != 0,
            "lpTriangle != NULL",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\VehiclePhysics/B5PhysicsHandlingDebugComponent.h", 762 /* ARTIST 0x825B4D8C */);


        mLastWallTriangle = *lpTriangle;
    }

    // BrnPhysics::Vehicle::DebugComponent::Update
    //   The per-car debug tick VehicleManager::UpdateVehiclePhysics calls once per live car with
    //   the sim timestep. It samples, it never drives anything: it accumulates time into the
    //   current gear's stats row, mirrors the four wheels' road-contact results and the car's
    //   speed, and returns. Nothing here is conditional on a debug-menu toggle -- the toggles are
    //   read by the render/HUD side, which is the dev-UI pass's work.
    void DebugComponent::Update(f32 lfTime)
    {
        // (1) Gear stats. The row for the gear currently being sampled keeps adding the timestep
        //     until the gear-stat report closes it; a closed row is left alone.
        if (!mGearStats[miCurrentGear].mbDoneUpdating)
        {
            mGearStats[miCurrentGear].mfTimeInGear = lfTime + mGearStats[miCurrentGear].mfTimeInGear;
        }

        // (2) Mirror each wheel's road-contact result (DWARF liWheel :213, leWheel :218; the console reads
        //     mpRaceCarPhysics at 0x250 again for every wheel and again for the speed).
        for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
        {
            EVehicleDrivenWheel leWheel = static_cast<EVehicleDrivenWheel>(liWheel);
            maRoadContacts[leWheel] = mpRaceCarPhysics->GetWheel(leWheel).GetRoadContact();
        }

        // (3) Mirror the car's speed. The console loads the whole mfSpeedMPH vector and keeps
        //     the x lane.
        mfSpeedMPH = mpRaceCarPhysics->GetSpeedMPH().GetFloat();
    }

    // BrnPhysics::Vehicle::DebugComponent::RecordDownForce
    //   The tail of VehiclePhysics::UpdateDownForce: mirror the magnitude of the down-force it just
    //   applied, for the suspension page of the debug menu. The console inlines this, storing the
    //   force vector's y lane (the only lane the force has).
    void DebugComponent::RecordDownForce(Vector3 lvDownForce)
    {
        mfDownForceY = lvDownForce.GetVector().y;
    }
}
}
