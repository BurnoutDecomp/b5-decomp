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
        rw::RGBA HandlingColour(u32 luPackedColour)
        {
            rw::RGBA lColour;
            lColour.m_rgba = luPackedColour;
            return lColour;
        }

        f32 HandlingMultiply(f32 a, f32 b)
        {
            const __vector4 va = {a,a,a,a}, vb = {b,b,b,b};
            return __vmulfp(va, vb).x;
        }
        f32 HandlingAdd(f32 a, f32 b)
        {
            const __vector4 va = {a,a,a,a}, vb = {b,b,b,b};
            return __vaddfp(va, vb).x;
        }
        f32 HandlingMultiplyAdd(f32 a, f32 b, f32 c)
        {
            const __vector4 va = {a,a,a,a}, vb = {b,b,b,b}, vc = {c,c,c,c};
            return __vmaddfp(va, vb, vc).x;
        }
        f32 HandlingNegativeMultiplySubtract(f32 a, f32 b, f32 c)
        {
            const __vector4 va = {a,a,a,a}, vb = {b,b,b,b}, vc = {c,c,c,c};
            return __vnmsubfp(va, vb, vc).x;
        }
        f32 HandlingDot3(const Vector3& a, const Vector3& b)
        {
            return __vmsum3fp(__lvx(&a, 0), __lvx(&b, 0)).x;
        }
        f32 HandlingReciprocal(f32 value)
        {
            const __vector4 v = {value,value,value,value};
            const __vector4 one = {1.0f,1.0f,1.0f,1.0f};
            __vector4 estimate = __vrefp(v);
            for (s32 i = 0; i < 2; ++i)
            {
                const __vector4 residual = __vnmsubfp(estimate, v, one);
                estimate = __vmaddfp(estimate, residual, estimate);
            }
            return estimate.x;
        }
        Vector3 MakeHandlingVector3(f32 x, f32 y, f32 z, f32 w)
        {
            const __vector4 value = {x,y,z,w};
            return Vector3(value);
        }

        Vector3 HandlingScale(Vector3 lValue, f32 lfScale)
        {
            const __vector4 lResult = {
                HandlingMultiply(lValue.GetVector().x, lfScale),
                HandlingMultiply(lValue.GetVector().y, lfScale),
                HandlingMultiply(lValue.GetVector().z, lfScale),
                HandlingMultiply(lValue.GetVector().w, lfScale)};
            return Vector3(lResult);
        }

        Vector3 HandlingAdd(Vector3 lA, Vector3 lB)
        {
            const __vector4 lResult = {
                HandlingAdd(lA.GetVector().x, lB.GetVector().x),
                HandlingAdd(lA.GetVector().y, lB.GetVector().y),
                HandlingAdd(lA.GetVector().z, lB.GetVector().z),
                HandlingAdd(lA.GetVector().w, lB.GetVector().w)};
            return Vector3(lResult);
        }

        Vector3 HandlingMultiplyAdd(Vector3 lA, f32 lfC, Vector3 lB)
        {
            const __vector4 lResult = {
                HandlingMultiplyAdd(lA.GetVector().x, lfC, lB.GetVector().x),
                HandlingMultiplyAdd(lA.GetVector().y, lfC, lB.GetVector().y),
                HandlingMultiplyAdd(lA.GetVector().z, lfC, lB.GetVector().z),
                HandlingMultiplyAdd(lA.GetVector().w, lfC, lB.GetVector().w)};
            return Vector3(lResult);
        }

        Vector3 HandlingNegate(Vector3 lValue)
        {
            u32 laBits[4];
            std::memcpy(laBits, &lValue, sizeof(laBits));
            for (s32 i = 0; i < 4; ++i)
                laBits[i] ^= 0x80000000u;
            std::memcpy(&lValue, laBits, sizeof(laBits));
            return lValue;
        }

        Vector3 HandlingCross(Vector3 lA, Vector3 lB)
        {
            // vmulfp, vnmsubfp, then the YZXW word permutation. Preserve
            // the rounded first product and fused subtraction separately.
            const __vector4 lResult = {
                HandlingNegativeMultiplySubtract(lA.GetVector().z, lB.GetVector().y,
                                                  HandlingMultiply(lA.GetVector().y, lB.GetVector().z)),
                HandlingNegativeMultiplySubtract(lA.GetVector().x, lB.GetVector().z,
                                                  HandlingMultiply(lA.GetVector().z, lB.GetVector().x)),
                HandlingNegativeMultiplySubtract(lA.GetVector().y, lB.GetVector().x,
                                                  HandlingMultiply(lA.GetVector().x, lB.GetVector().y)),
                HandlingNegativeMultiplySubtract(lA.GetVector().w, lB.GetVector().w,
                                                  HandlingMultiply(lA.GetVector().w, lB.GetVector().w))};
            return Vector3(lResult);
        }

        Vector3 HandlingWorldToBodyDirection(const Matrix44Affine& lrTransform, Vector3 lDirection)
        {
            // ARTIST 825D9D0C..825D9DD8 / 825D9DDC..825D9EA0 inline the
            // general 3x3 adjugate inverse, including two reciprocal steps.
            const Vector3 lYZ = HandlingCross(lrTransform.yAxis, lrTransform.zAxis);
            const Vector3 lZX = HandlingCross(lrTransform.zAxis, lrTransform.xAxis);
            const Vector3 lXY = HandlingCross(lrTransform.xAxis, lrTransform.yAxis);
            const f32 lfDeterminant = HandlingDot3(lrTransform.xAxis, lYZ);
            const f32 lfReciprocal = HandlingReciprocal(lfDeterminant);
            // The original merges duplicate the inverse Y component in W.
            const Vector3 lRowX = HandlingScale(MakeHandlingVector3(lYZ.GetVector().x, lZX.GetVector().x, lXY.GetVector().x, lZX.GetVector().x), lfReciprocal);
            const Vector3 lRowY = HandlingScale(MakeHandlingVector3(lYZ.GetVector().y, lZX.GetVector().y, lXY.GetVector().y, lZX.GetVector().y), lfReciprocal);
            const Vector3 lRowZ = HandlingScale(MakeHandlingVector3(lYZ.GetVector().z, lZX.GetVector().z, lXY.GetVector().z, lZX.GetVector().z), lfReciprocal);
            return HandlingMultiplyAdd(lRowZ, lDirection.GetVector().z,
                HandlingMultiplyAdd(lRowY, lDirection.GetVector().y, HandlingScale(lRowX, lDirection.GetVector().x)));
        }

        Vector2 HandlingForcePoint(Vector2 lCentre, Vector3 lDirection, f32 lfForce)
        {
            const f32 lfForceScale = HandlingMultiply(0.0001f, lfForce);
            const f32 lfX = HandlingMultiply(HandlingMultiply(lDirection.GetVector().x, -30.0f), lfForceScale);
            const f32 lfZ = HandlingMultiply(HandlingMultiply(lDirection.GetVector().z, -30.0f), lfForceScale);
            // vperm mask 82CDA350 is {X,Z,X,X}, followed by vaddfp.
            const __vector4 lResult = {
                HandlingAdd(lCentre.mV.x, lfX), HandlingAdd(lCentre.mV.y, lfZ),
                HandlingAdd(lCentre.mV.z, lfX), HandlingAdd(lCentre.mV.w, lfX)};
            Vector2 lPoint;
            lPoint.mV = lResult;
            return lPoint;
        }

        void AssertHandlingWheelPosition(Vector3 lPosition)
        {
            if (!(lPosition.GetVector().x == lPosition.GetVector().x && lPosition.GetVector().y == lPosition.GetVector().y && lPosition.GetVector().z == lPosition.GetVector().z))
            {
                CgsDev::Assert::BeginAssert();
                char lacMessage[CgsDev::Assert::KI_MESSAGEBUFFERSIZE];
                CgsDev::StrStream lMessage(lacMessage, sizeof(lacMessage));
                lMessage << "Invalid wheel position: ";
                lMessage.AppendFormat("(%f, %f, %f)", static_cast<double>(lPosition.GetVector().x),
                                      static_cast<double>(lPosition.GetVector().y), static_cast<double>(lPosition.GetVector().z));
                lMessage << ", please tell Graham D.";
                CgsDev::Assert::FireAssert(lacMessage,
                    CGS_ASSERT_LOCATION("..\\..\\..\\GameSource\\Physics/VehicleManager/VehiclePhysics/Wheel.h", 412));
                CgsDev::Assert::EndAssert();
            }
        }

        void DrawHandlingLine(CgsDev::StrStream& lOutputStream, CgsDev::Debug2DImmediateRender* lpDisplay,
                              f32& lfY, s32 liOriginalLine)
        {
            if (!(std::strlen(lOutputStream.GetBuffer()) < 2000))
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert(
                    "strlen( lOutputStream.GetBuffer() ) < 2000",
                    CGS_ASSERT_LOCATION("d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/VehiclePhysics/B5PhysicsHandlingDebugComponent.cpp",
                    liOriginalLine));
                CgsDev::Assert::EndAssert();
            }
            // Original vaddfp followed by a Y-lane-only insert, before draw.
            lfY = HandlingAdd(lfY, 18.0f);
            lpDisplay->DrawText(lOutputStream.GetBuffer(), 50.0f, lfY, 15.0f, rw::RGBA(255, 255, 255, 255));
            lOutputStream.Reset();
        }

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
        mafInertia[0] = mpRaceCarPhysics->mLocalInverseInertia.xAxis.GetVector().x * 100.0f;
        mafInertia[1] = mpRaceCarPhysics->mLocalInverseInertia.yAxis.GetVector().y * 100.0f;
        mafInertia[2] = mpRaceCarPhysics->mLocalInverseInertia.zAxis.GetVector().z * 100.0f;
        // ARTIST loads the same COM-offset X lane three times at 825DA59C,
        // 825DA5A8 and 825DA5B4; retain that original aliasing.
        for (s32 liAxis = 0; liAxis < 3; ++liAxis)
            mafHackComOffset[liAxis] = mpRaceCarPhysics->mpAttribs->mBaseAttribs.mCOMOffset.GetVector().x;
        const Engine& lrEngine = mpRaceCarPhysics->mEngine;
        const Vector4& lrDrive = lrEngine.mvEngineDrive_ReactionTorque_FlyWheelAngularVelocity_ClutchDelay;
        const Vector4& lrClutch = lrEngine.mvClutchFactor_RPM_CurrentGearChangeTime;
        mfRPM = lrClutch.GetVector().y;
        mfEngineDrive = lrDrive.GetVector().x;
        mfReactionTorque = lrDrive.GetVector().y;
        mfFlyWheelAngularVelocity = lrDrive.GetVector().z;
        mfClutchDelay = lrDrive.GetVector().w;
        mfClutchFactor = lrClutch.GetVector().x;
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
            lpDisplay->DrawArrow(lStart, lEnd, HandlingColour(0xFFFFFFFFu));
            if (maRoadContacts[liWheel].mbIsOnGround)
                lpDisplay->DrawPoint(maRoadContacts[liWheel].mPosition, HandlingColour(0xFF0000FFu));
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
                                      HandlingColour(0xFF0000FFu));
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
        lpDisplay->DrawArrow(lLineStart, lLineEnd, HandlingColour(0xFFFFFFFFu));
        if (lpResults->mbValid)
        {
            lpDisplay->DrawPoint(lpResults->mIntersectionPosition, HandlingColour(0xFF0000FFu));
            lpDisplay->DrawArrow(lpResults->mIntersectionPosition,
                lpResults->mIntersectionPosition + lpResults->mIntersectionNormal, HandlingColour(0xFF0000FFu));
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
                const Vector3 lWheelPos = mpRaceCarPhysics->GetWheelsWorldTransfrom(
                    static_cast<EVehicleDrivenWheel>(lu8Wheel), false).wAxis;
                lpDisplay->DrawArrow(lWheelPos, lWheelPos + maSuspensionForces[lu8Wheel] / KF_SUSPENSION_FORCE_DIVIDER,
                                     rw::RGBA(255, 255, 255, 255));
                lpDisplay->DrawHollowSphere(lWheelPos, mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(lu8Wheel)).GetRadius(),
                                            rw::RGBA(255, 255, 255, 255));
            }
        }
    }

    // ARTIST 825DA7E8: three camera-facing rate bars at the vehicle, with
    // world-space titles. ARTIST directly calls Debug3D primitives here.
    void DebugComponent::DrawAngularVelocity(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        CGS_ASSERT_AT(lpDisplay != 0, "lpDisplay != NULL", CGS_ARTIST_B5PHYSICSHANDLINGDEBUGCOMPONENT_FILE, 1409);
        const Vector3 lPosition = mpRaceCarPhysics->GetGraphicsVehicleTransform().wAxis;
        Vector4 lDeterminant;
        const rw::math::vpu::Matrix44 lInverse = rw::math::vpu::Inverse(
            lpDisplay->GetViewProjectionMatrix(), lDeterminant);
        const Vector2 lScreenSize = lpDisplay->GetVirtualScreenSize();
        const f32 lfAspectScale = HandlingMultiply(HandlingReciprocal(lScreenSize.mV.x), lScreenSize.mV.y);
        const Vector3 lCameraRight = HandlingScale(
            MakeHandlingVector3(lInverse.xAxis.GetVector().x, lInverse.xAxis.GetVector().y, lInverse.xAxis.GetVector().z, lInverse.xAxis.GetVector().w), lfAspectScale);
        const __vector4 lCameraUpVector = {
            lInverse.yAxis.GetVector().x, lInverse.yAxis.GetVector().y,
            lInverse.yAxis.GetVector().z, lInverse.yAxis.GetVector().w};
        const Vector3 lCameraUp(lCameraUpVector);
        const Matrix44Affine lBodyTransform = mpRaceCarPhysics->GetTransform();
        const Vector3 lAngularVelocity = mpRaceCarPhysics->GetAngularVelocity();
        const f32 lafRates[3] = {
            HandlingDot3(lAngularVelocity, lBodyTransform.xAxis) * 2.0f,
            HandlingDot3(lAngularVelocity, lBodyTransform.yAxis) * 2.0f,
            HandlingDot3(lAngularVelocity, lBodyTransform.zAxis) * 2.0f};
        const f32 lafHeights[3] = {2.1f, 1.6f, 1.1f};
        const u32 lauColours[3] = {0xFF0000FFu, 0xFF00FF00u, 0xFFFF0000u};
        const char* const lapcTitles[3] = {"Pitch", "Yaw", "Roll"};
        for (s32 liAxis = 0; liAxis < 3; ++liAxis)
        {
            const Vector3 lCentre = HandlingMultiplyAdd(MakeHandlingVector3(0.0f, 1.0f, 0.0f, 0.0f),
                                                         lafHeights[liAxis], lPosition);
            const Vector3 lUpper = HandlingScale(lCameraUp, 0.15f);
            const Vector3 lLower = HandlingScale(lCameraUp, -0.15f);
            // Original scalar fsel on -rate; an unordered rate keeps NaN in
            // the positive endpoint and chooses zero for the negative one.
            const f32 lfRate = lafRates[liAxis];
            const f32 lfNegative = -lfRate >= 0.0f ? lfRate : 0.0f;
            const f32 lfPositive = -lfRate >= 0.0f ? 0.0f : lfRate;
            const Vector3 lNegative = HandlingAdd(lCentre, HandlingScale(lCameraRight, lfNegative));
            const Vector3 lPositive = HandlingAdd(lCentre, HandlingScale(lCameraRight, lfPositive));
            const rw::RGBA lColour = HandlingColour(lauColours[liAxis]);
            lpDisplay->DrawSolidQuad(HandlingAdd(lNegative, lLower), HandlingAdd(lPositive, lLower),
                                      HandlingAdd(lPositive, lUpper), HandlingAdd(lNegative, lUpper), lColour);
            lpDisplay->DrawLine(HandlingAdd(lCentre, lUpper), HandlingAdd(lCentre, lLower),
                                  HandlingColour(0xFFFFFFFFu));
            const Vector3 lTitle = HandlingMultiplyAdd(lCameraRight, -0.1f,
                HandlingMultiplyAdd(lUpper, 2.0f, lCentre));
            lpDisplay->DrawText(lTitle, lapcTitles[liAxis], 13.0f, lColour);
        }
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
            for (s32 liWheel = 0; liWheel < 4; ++liWheel)
            {
                const Matrix44Affine lTransform = mpRaceCarPhysics->GetTransform();
                AssertHandlingWheelPosition(mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheel)).mPosition);
                const Vector3 lLocalPosition = mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheel)).mPosition;
                Vector3 lWorldPosition = HandlingMultiplyAdd(lTransform.xAxis, lLocalPosition.GetVector().x, lTransform.wAxis);
                lWorldPosition = HandlingMultiplyAdd(lTransform.yAxis, lLocalPosition.GetVector().y, lWorldPosition);
                lWorldPosition = HandlingMultiplyAdd(lTransform.zAxis, lLocalPosition.GetVector().z, lWorldPosition);
                lpDisplay->DrawSphere(lWorldPosition, mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheel)).mSlipVariables.GetVector().w,
                                        HandlingColour(0xFFFFFFFFu));
            }
            lpDisplay->SetZTestEnable(CgsDev::Debug3DImmediateRender::E_ZTEST_ON);
        }
        if (mbRenderHandlingBody)
        {
            const Vector3 lHalfExtent = mpRaceCarPhysics->GetHalfExtent();
            lpDisplay->DrawBox(HandlingNegate(lHalfExtent), lHalfExtent,
                                 mpRaceCarPhysics->GetGraphicsVehicleTransform(), HandlingColour(0xFFFFFFFFu));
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
    void DebugComponent::RenderTireFrictions(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        CgsDev::DebugInterface lDebug;
        const CgsDev::DebugUI::Metrics lMetrics = lDebug.GetUI().GetMetrics();
        const f32 lfMidX = lMetrics.mfScreenWidth * 0.5f;
        const f32 lfBaseY = (lMetrics.mfScreenHeight - lMetrics.mfScreenBorderBottom) - 450.0f;
        for (s32 liWheel = 0; liWheel < 4; ++liWheel)
        {
            const Wheel& lrWheel = mpRaceCarPhysics->GetWheel(static_cast<EVehicleDrivenWheel>(liWheel));
            const Matrix44Affine lTransform = mpRaceCarPhysics->GetTransform();
            const Vector3 lLongDirection = HandlingWorldToBodyDirection(lTransform, lrWheel.mWheelLongDirection);
            const Vector3 lLatDirection = HandlingWorldToBodyDirection(lTransform, lrWheel.mWheelLatDirection);
            CGS_ASSERT_AT(lrWheel.mpTireAttribs != 0, "mpTireAttribs != NULL", CGS_ARTIST_WHEEL_H_FILE, 549);
            const Wheel::TireAttribs& lrTire = *lrWheel.mpTireAttribs;
            CgsDev::RGBA lWheelColour = rw::RGBA(0, 0, 255, 255);
            if (lrWheel.mRoadContact.mbIsOnGround)
                lWheelColour = lrWheel.mbBrokenAdhesiveLimit ? rw::RGBA(255, 0, 0, 255) : rw::RGBA(0, 255, 0, 255);
            const f32 lfX = (liWheel & 1) ? lfMidX - 100.0f : lfMidX + 100.0f;
            const f32 lfY = static_cast<f32>(liWheel >> 1) * 250.0f + lfBaseY;
            lpDisplay->DrawBox(lfX - 5.0f, lfY - 15.0f, lfX + 5.0f, lfY + 15.0f, lWheelColour);
            const Vector2 lCentre(lfX, lfY);
            lpDisplay->DrawLine(lCentre, HandlingForcePoint(lCentre, lLongDirection, lrWheel.mForceVariables.GetVector().x),
                                  rw::RGBA(0, 0, 0, 255));
            const f32 lfNormalLoad = HandlingMultiplyAdd(lrWheel.mSpeedAndMassOnWheelVariables.GetVector().z,
                                                          9.81f, mpRaceCarPhysics->GetDownForce().GetFloat());
            // These radius stages are scalar fmuls, after the VMX load FMA.
            const f32 lfFrictionRadius = ((lrTire.maPackedVariables.GetVector().x * lfNormalLoad) * 0.0001f) * 30.0f;
            lpDisplay->DrawCircle(lCentre, lfFrictionRadius, 64, rw::RGBA(0, 0, 255, 255));
            const f32 lfAdhesiveRadius = (lrTire.maPackedVariables.GetVector().z * 0.0001f) * 30.0f;
            lpDisplay->DrawCircle(lCentre, lfAdhesiveRadius, 64, rw::RGBA(255, 0, 0, 255));
            lpDisplay->DrawLine(lCentre, HandlingForcePoint(lCentre, lLatDirection, lrWheel.mForceVariables.GetVector().y),
                                  rw::RGBA(0, 0, 0, 255));
            if (lrWheel.mbBrokenAdhesiveLimit)
            {
                lpDisplay->DrawLine(lCentre, HandlingForcePoint(lCentre, lLongDirection, lrWheel.mForceVariables.GetVector().z),
                                      rw::RGBA(255, 0, 0, 255));
                lpDisplay->DrawLine(lCentre, HandlingForcePoint(lCentre, lLatDirection, lrWheel.mForceVariables.GetVector().w),
                                      rw::RGBA(255, 0, 0, 255));
            }
        }
    }

    // ARTIST 82603268: only an upward gear transition closes the previous
    // row and records outgoing speed/RPM. Downward transitions change the
    // current row and may reset its time, without filling the downshift fields.
    void DebugComponent::UpdateAndRenderGearStats(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        const s32 liGear = mpRaceCarPhysics->mEngine.GetGear();
        if (liGear != miCurrentGear)
        {
            if (liGear > miCurrentGear)
            {
                GearStats& lrPrevious = mGearStats[miCurrentGear];
                if (!lrPrevious.mbDoneUpdating)
                {
                    lrPrevious.mfSpeedOutOfGearGoingUp = mpRaceCarPhysics->GetSpeedMPH().GetFloat();
                    lrPrevious.mbDoneUpdating = true;
                    lrPrevious.mfRpmWhenChangedOutGoingUp = mfLastFrameRpm;
                }
                GearStats& lrCurrent = mGearStats[liGear];
                if (!lrCurrent.mbDoneUpdating)
                    lrCurrent.mfRpmWhenChangedInGoingUp =
                        mpRaceCarPhysics->mEngine.mvClutchFactor_RPM_CurrentGearChangeTime.GetVector().y;
            }
            miCurrentGear = liGear;
            if (!mGearStats[liGear].mbDoneUpdating)
                mGearStats[liGear].mfTimeInGear = 0.0f;
        }
        mfLastFrameRpm = mpRaceCarPhysics->mEngine.mvClutchFactor_RPM_CurrentGearChangeTime.GetVector().y;

        const s32 KU_STRING_BUFFER_SIZE = 2000;
        char lacText[KU_STRING_BUFFER_SIZE];
        CgsDev::StrStream lOutputStream(lacText, KU_STRING_BUFFER_SIZE);
        f32 lfY = 50.0f;
        for (s32 liRow = 0; liRow < 6; ++liRow)
        {
            if (liRow == 0)
            {
                lOutputStream << "Reverse: \t";
                DrawHandlingLine(lOutputStream, lpDisplay, lfY, 1002);
            }
            else
            {
                lOutputStream << "Gear " << static_cast<u32>(liRow) << ": \t";
                DrawHandlingLine(lOutputStream, lpDisplay, lfY, 1010);
            }
            const GearStats& lrRow = mGearStats[liRow];
            lOutputStream << "Time in gear: " << lrRow.mfTimeInGear;
            DrawHandlingLine(lOutputStream, lpDisplay, lfY, 1018);
            lOutputStream << "\t\t\tSpeed when changing up: " << lrRow.mfSpeedOutOfGearGoingUp;
            DrawHandlingLine(lOutputStream, lpDisplay, lfY, 1024);
            lOutputStream << "\t\t\tRpm when changed in: " << lrRow.mfRpmWhenChangedInGoingUp;
            DrawHandlingLine(lOutputStream, lpDisplay, lfY, 1030);
            lOutputStream << "\t\t\tRpm when changed out: " << lrRow.mfRpmWhenChangedOutGoingUp;
            DrawHandlingLine(lOutputStream, lpDisplay, lfY, 1036);
        }
        lOutputStream << "Rpm: " << mfLastFrameRpm;
        DrawHandlingLine(lOutputStream, lpDisplay, lfY, 1042);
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
        const CgsDev::RGBA lAxisColour = rw::RGBA(0, 0, 0, 255);
        const CgsDev::RGBA lCurveColour = rw::RGBA(0, 0, 255, 255); // dword_82FBA2A4
        const Vector2 lOrigin = GetPointOnGraph(0.0f, 0.0f);
        lpDisplay->DrawLine(GetPointOnGraph(0.0f, mAxisRanges.mV.y), lOrigin, lAxisColour);
        lpDisplay->DrawLine(lOrigin, GetPointOnGraph(mAxisRanges.mV.x, 0.0f), lAxisColour);
        const Vector4& lrCurve = mpGripCurve->maGripVariables;
        const Vector2 lPeak = GetPointOnGraph(lrCurve.GetVector().x, lrCurve.GetVector().z);
        const Vector2 lFloor = GetPointOnGraph(lrCurve.GetVector().y, lrCurve.GetVector().w);
        lpDisplay->DrawLine(lOrigin, lPeak, lCurveColour);
        lpDisplay->DrawLine(lPeak, lFloor, lCurveColour);
        lpDisplay->DrawLine(lFloor, GetPointOnGraph(mAxisRanges.mV.x, lrCurve.GetVector().w), lCurveColour);
        PlotSlipRatioLabel(lpDisplay, mAxisRanges.mV.x, lAxisColour);
        PlotCoefficientLabel(lpDisplay, mAxisRanges.mV.y, lAxisColour);
        PlotSlipRatioLabel(lpDisplay, lrCurve.GetVector().x, lAxisColour);
        PlotSlipRatioLabel(lpDisplay, lrCurve.GetVector().y, lAxisColour);
        PlotCoefficientLabel(lpDisplay, lrCurve.GetVector().z, lAxisColour);
        PlotCoefficientLabel(lpDisplay, lrCurve.GetVector().w, lAxisColour);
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
        lpDisplay->DrawText(lacLabelText, lTextPos.GetX(), lTextPos.GetY(), 18.0f, lColour);   // 18.0f: 0x8208F9DC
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
        lTextPos.GetX() -= 18.0f;
        lTextPos.GetY() += 9.0f;   // 0x82004EF8
        lpDisplay->DrawText(lacLabelText, lTextPos.GetX(), lTextPos.GetY(), 18.0f, lColour);   // 18.0f: 0x8208F9DC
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

        mpRaceCarPhysics = lpRaceCarPhysics;
        mfLastFrameRpm   = 0.0f;

        // The last-wall-triangle record: four zero vectors, then the three edge cosines. The
        // console issues the vectors out of address order (the normal first); they are independent.
        mLastWallTriangle.mVertex0.SetZero();
        mLastWallTriangle.mVertex1.SetZero();
        mLastWallTriangle.mVertex2.SetZero();
        mLastWallTriangle.mNormal.SetZero();
        mLastWallTriangle.mfEdgeCosine0 = 0.0f;
        mLastWallTriangle.mfEdgeCosine1 = 0.0f;
        mLastWallTriangle.mfEdgeCosine2 = 0.0f;

        // Every draw / report toggle the component's render side reads, off. (The two the console
        // seeds later, interleaved with the crash-velocity scratch, are below where it puts them.)
        mbRenderCOMPosition           = false;
        mbRenderHandlingBody          = false;
        mbOutputGearStats             = false;
        mbOutputDeformationStats      = false;
        mbShowTireFrictions           = false;
        mbRenderFrontWheelsGripCurves = false;
        mbRenderRearWheelsGripCurves  = false;
        mbDrawTractionLines           = false;
        mbDrawTractionLineNormals     = false;
        mbDrawAboveGroundLineTest     = false;
        mbDrawLastWallTriangle        = false;
        mbStoredPhysics               = false;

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

        // Construct stored this when VehicleManager::PrepareData built the per-car components.
        RaceCarPhysics* lpCar = mpRaceCarPhysics;

        // (2) Mirror each wheel's road-contact result. The console copies the leading 0x2C bytes of
        //     the wheel -- exactly Wheel::RoadContact -- and leaves the four pad bytes of each
        //     0x30-byte destination untouched.
        //     DWARF names liWheel :213 / leWheel :218 and calls Wheel::RoadContact::operator=, but the
        //     tree declares that operator without a body (Wheel.h:79), so the assignment form would be
        //     an unresolved external in the strict XEX link (reviewFH). Kept field-wise until it is bodied.
        for (u32 luWheel = 0; luWheel < eNumDrivenWheels; ++luWheel)
        {
            const Wheel::RoadContact& lrSource =
                lpCar->GetWheel(static_cast<EVehicleDrivenWheel>(luWheel)).GetRoadContact();
            Wheel::RoadContact& lrMirror = maRoadContacts[luWheel];

            lrMirror.mPosition               = lrSource.mPosition;
            lrMirror.mNormal                 = lrSource.mNormal;
            lrMirror.mfLineDistanceToRoad    = lrSource.mfLineDistanceToRoad;
            lrMirror.mCollisionTag           = lrSource.mCollisionTag;
            lrMirror.mbIsOnGround            = lrSource.mbIsOnGround;
            lrMirror.mbWasOnGroundLastUpdate = lrSource.mbWasOnGroundLastUpdate;
            lrMirror.mbIsCloseToGround       = lrSource.mbIsCloseToGround;
            lrMirror.mbLineTestIsValid       = lrSource.mbLineTestIsValid;
        }

        // (3) Mirror the car's speed. The console loads the whole mfSpeedMPH vector and keeps
        //     the x lane.
        mfSpeedMPH = lpCar->GetSpeedMPH().GetFloat();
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
