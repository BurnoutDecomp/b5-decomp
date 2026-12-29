// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. PhysicalTrafficManagerDebugComponent::DrawCatchupTargets 0x825ED0C0): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManagerDebugComponent.h"
#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager.h" // manager storage and pools
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsBox.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/Wheel.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverControls.h"
#include "rw/math/vpu/matrix44affine_operation.h" // TransformPoint / TransformVector
#include "rw/math/vpu/matrix44_operation.h"       // full view-projection inverse
#include "rw/math/vpu/vector3_operation.h"         // Cross / Normalize / IsValid
#include "SDKs/EATech/include/rw/math/vpu/detail/trig_operation_inline.h"   // Tan / DegToRad

#include <cstddef>   // offsetof (layout asserts)
#define CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnPhysicalTrafficManagerDebugComponent.cpp"
// BrnPhysics::Vehicle::PhysicalTrafficManagerDebugComponent - Construct, the debug menu page, and
// the ARTIST-attested world-render path for physical traffic.
#define CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\BrnPhysicalTrafficManager.h"
namespace BrnPhysics
{
namespace Vehicle
{
    // RenderControls @0x825CA2B8. DWARF locals :699..:768 (PS3 lines :693..:771): the controls drawn on a screen-aligned
    // billboard above the vehicle, whose axes are the first two rows of the inverse view-projection matrix.
    void PhysicalTrafficManagerDebugComponent::RenderControls(
        Vector3 lVehiclePos, const BrnPlayerDriverControls* lpControls,
        CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        CGS_ASSERT_AT(lpControls, "lpControls", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 695); // :695
        CGS_ASSERT_AT(lpDisplay, "lpDisplay", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 696);   // :696

        Vector3 lBase = lVehiclePos + Vector3(0.0f, 2.5f, 0.0f); // 0x82005548
        Vector3 lScreenBase = rw::math::vpu::TransformPoint(lBase, lpDisplay->GetViewProjectionMatrix());
        if (lScreenBase.Z() < rw::math::fpu::TOLERANCE) // PS3 0x6D5EB4 loads the constant by its name; 0x82013F90 here, see BrnSensorSpec.cpp
        {
            return;
        }

        Matrix44 lInvVP = rw::math::vpu::Inverse(lpDisplay->GetViewProjectionMatrix());
        Vector3 lScreenUp;
        Vector3 lScreenRight;
        lScreenUp = lInvVP.yAxis;
        lScreenRight = lInvVP.xAxis;
        lScreenRight *= lpDisplay->GetVirtualScreenSize().Y() / lpDisplay->GetVirtualScreenSize().X();   // :714

        static const rw::RGBA K_BAR_SCALE_COL(180, 140, 0, 255);         // 0x82FBA074

        {
            static const f32 KF_STEERING_BAR_HLEN = 2.0f;                           // 0x82001D9C
            static const f32 KF_STEERING_MARKER_HHEIGHT = 0.2f;                     // 0x82004744
            static const rw::RGBA K_STEERING_MARKER_COL(255, 140, 0, 255);   // 0x82FBA070

            Vector3 lSteerBarLeft = lBase - lScreenRight * KF_STEERING_BAR_HLEN;
            Vector3 lSteerBarRight = lBase + lScreenRight * KF_STEERING_BAR_HLEN;
            lpDisplay->DrawLine(lSteerBarLeft, lSteerBarRight, K_BAR_SCALE_COL);
            Vector3 lSteerMarkerPos = lBase + lScreenRight * (lpControls->mfSteering * KF_STEERING_BAR_HLEN);
            Vector3 lSteerMarkerTop = lSteerMarkerPos + lScreenUp * KF_STEERING_MARKER_HHEIGHT;
            Vector3 lSteerMarkerBottom = lSteerMarkerPos - lScreenUp * KF_STEERING_MARKER_HHEIGHT;
            lpDisplay->DrawLine(lSteerMarkerTop, lSteerMarkerBottom, K_STEERING_MARKER_COL);
        }

        {
            static const Vector2 K_BRAKE_OFFSET_POS(-0.8f, 0.4f);            // 0x82FBA060 (0x8200D564 / 0x8200473C)
            static const f32 KF_BRAKE_BAR_HEIGHT = 1.5f;                            // 0x820945DC
            static const f32 KF_BRAKE_BAR_HWIDTH = 0.3f;                            // 0x82004740
            static const rw::RGBA K_BRAKE_MARKER_COL(180, 60, 60, 230);      // 0x82FBA050
            Vector3 lBrakeBase = lBase + lScreenRight * K_BRAKE_OFFSET_POS.X() + lScreenUp * K_BRAKE_OFFSET_POS.Y();
            lpDisplay->DrawLine(lBrakeBase, lBrakeBase + lScreenUp * KF_BRAKE_BAR_HEIGHT, K_BAR_SCALE_COL);
            Vector3 lBrakeHDelta = lScreenRight * KF_BRAKE_BAR_HWIDTH;
            Vector3 lBrakeVDelta = lScreenUp * (lpControls->mfBrake * KF_BRAKE_BAR_HEIGHT);
            Vector3 lBrakeBarBL = lBrakeBase - lBrakeHDelta;
            Vector3 lBrakeBarBR = lBrakeBase + lBrakeHDelta;
            Vector3 lBrakeBarTR = lBrakeBarBR + lBrakeVDelta;
            Vector3 lBrakeBarTL = lBrakeBarBL + lBrakeVDelta;
            lpDisplay->DrawSolidQuad(lBrakeBarBL, lBrakeBarBR, lBrakeBarTR, lBrakeBarTL, K_BRAKE_MARKER_COL);
        }

        {
            static const Vector2 K_GAS_OFFSET_POS(0.8f, 0.4f);               // 0x82FBA040 (0x8208F9C8 / 0x8200473C)
            static const f32 KF_GAS_BAR_HEIGHT = 1.5f;                              // 0x820945DC
            static const f32 KF_GAS_BAR_HWIDTH = 0.3f;                              // 0x82004740
            static const rw::RGBA K_GAS_MARKER_COL(60, 60, 180, 230);        // 0x82FBA034
            Vector3 lGasBase = lBase + lScreenRight * K_GAS_OFFSET_POS.X() + lScreenUp * K_GAS_OFFSET_POS.Y();
            lpDisplay->DrawLine(lGasBase, lGasBase + lScreenUp * KF_GAS_BAR_HEIGHT, K_BAR_SCALE_COL);
            Vector3 lGasHDelta = lScreenRight * KF_GAS_BAR_HWIDTH;
            Vector3 lGasVDelta = lScreenUp * (lpControls->mfGas * KF_GAS_BAR_HEIGHT);
            Vector3 lGasBarBL = lGasBase - lGasHDelta;
            Vector3 lGasBarBR = lGasBase + lGasHDelta;
            Vector3 lGasBarTR = lGasBarBR + lGasVDelta;
            Vector3 lGasBarTL = lGasBarBL + lGasVDelta;
            lpDisplay->DrawSolidQuad(lGasBarBL, lGasBarBR, lGasBarTR, lGasBarTL, K_GAS_MARKER_COL);
        }
    }

    // ========================================================================================
    // PhysicalTrafficManagerDebugComponent::Construct
    // DWARF: BrnPhysicalTrafficManagerDebugComponent.cpp:54  `void Construct(PhysicalTrafficManager *)`
    //
    // The X360 build INLINED this into PhysicalTrafficManager::Construct, so no out-of-line
    // symbol survives; the store set below is transcribed from that expansion
    // (0x82636DF8..0x82636E28, r29 == the component base). The base's own Construct survives as
    // a real call there -- `bl 0x8284CB38`, which is a single `blr`: the ICF representative for
    // every empty function in the image (IDA labels it BaseCollisionGenerator::Destruct).
    //
    // The one non-zero default is mfAirRamLengthScale = 5.0f (flt_8200426C, read out of the
    // image as 40 A0 00 00). It is a plain scalar-pool constant, not one of the static-init-
    // filled slots that read zero in the image.
    // ========================================================================================
    void PhysicalTrafficManagerDebugComponent::Construct(PhysicalTrafficManager* lpTrafficManager)
    {
        CgsDev::DebugComponent::Construct();   // ARTIST 0x82636DF8 (folded at 0x8284CB38)

        mpTrafficManager           = lpTrafficManager;  // stw  r31,   0x0C(r29)
        mbDrawTrafficAirRams       = false;             // stb  0,     0x10(r29)
        mfAirRamLengthScale        = 5.0f;              // stfs 5.0f,  0x14(r29)   flt_8200426C
        mbDrawDriverControls       = false;             // stb  0,     0x18(r29)
        mbDrawPhysicalTraffic      = false;             // stb  0,     0x19(r29)
        mbDrawJoints               = false;             // stb  0,     0x1A(r29)
        mbDrawSimpleTraffic        = false;             // stb  0,     0x1B(r29)
        mbDrawTrafficUsingBoxWorld = false;             // stb  0,     0x1C(r29)
        mbDrawCatchupTargets       = false;             // stb  0,     0x1D(r29)
        mbDrawResetOnWaterHeight   = false;             // stb  0,     0x1E(r29)
    }

    // ========================================================================================
    // Layout pins. Never called -- exists only so offsetof() can see the private members.
    // X360-RELATIVE: the base's vtable pointer and mpTrafficManager both widen on x64, so the
    // absolute X360 offsets (+12 .. +30) cannot be asserted; every delta below can, and each one
    // is a gap between two of the asm's own store targets.
    // ========================================================================================
    void PhysicalTrafficManagerDebugComponent::_AssertLayout()
    {
        typedef PhysicalTrafficManagerDebugComponent D;
        CGS_STATIC_ASSERT((offsetof(D, mbDrawTrafficAirRams) - offsetof(D, mpTrafficManager) == sizeof(void*)),
                      "mbDrawTrafficAirRams follows the manager pointer (X360 +12 -> +16)");
        CGS_STATIC_ASSERT((offsetof(D, mfAirRamLengthScale) - offsetof(D, mbDrawTrafficAirRams) == 4),
                      "mfAirRamLengthScale is one word past the air-ram flag (X360 +16 -> +20)");
        CGS_STATIC_ASSERT((offsetof(D, mbDrawDriverControls)       - offsetof(D, mfAirRamLengthScale)  == 4), "X360 +20 -> +24");
        CGS_STATIC_ASSERT((offsetof(D, mbDrawPhysicalTraffic)      - offsetof(D, mbDrawDriverControls) == 1), "X360 +25");
        CGS_STATIC_ASSERT((offsetof(D, mbDrawJoints)               - offsetof(D, mbDrawDriverControls) == 2), "X360 +26");
        CGS_STATIC_ASSERT((offsetof(D, mbDrawSimpleTraffic)        - offsetof(D, mbDrawDriverControls) == 3), "X360 +27");
        CGS_STATIC_ASSERT((offsetof(D, mbDrawTrafficUsingBoxWorld) - offsetof(D, mbDrawDriverControls) == 4), "X360 +28");
        CGS_STATIC_ASSERT((offsetof(D, mbDrawCatchupTargets)       - offsetof(D, mbDrawDriverControls) == 5), "X360 +29");
        CGS_STATIC_ASSERT((offsetof(D, mbDrawResetOnWaterHeight)   - offsetof(D, mbDrawDriverControls) == 6), "X360 +30");
    }

    // @0x827DBA50  BrnPhysics::Vehicle::PhysicalTrafficManagerDebugComponent::GetName
    //   lis r11,aPhysicalTraffi@ha ; addi r3,r11,aPhysicalTraffi@l "Physical traffic" ; blr
    const char* PhysicalTrafficManagerDebugComponent::GetName() const
    {
        return "Physical traffic";
    }

    // ========================================================================================
    // OnActivate @0x8261C678
    // ========================================================================================
    void PhysicalTrafficManagerDebugComponent::OnActivate()
    {
        RegisterFunction(&PhysicalTrafficManagerDebugComponent::ResetTrafficAboveWater, this,
                         "Reset traffic on water");
        RegisterVariable(&mbDrawCatchupTargets, "Draw catchup targets");
        RegisterVariable(&mbDrawSimpleTraffic, "Draw simple traffic");
        RegisterVariable(&mbDrawPhysicalTraffic, "Draw physical traffic");
        RegisterVariable(&mbDrawJoints, "Draw joints");
        RegisterVariable(&mbDrawTrafficUsingBoxWorld, "Draw box-triangle tests");

        RegisterVariable(&mpTrafficManager->mbAllowArticulatedJointBreaking,
                         "Allow breaking joints");
        RegisterVariable(&mpTrafficManager->mArticulatedJointPool.mfSwingAngleDegrees,
                         "Max joint swing angle");
        RegisterVariable(&mpTrafficManager->mArticulatedJointPool.mfMaxSwingVelocityDegrees,
                         "Max joint swing velocity");
        SetRange(&mpTrafficManager->mArticulatedJointPool.mfSwingAngleDegrees, 0.0f, 360.0f);
        SetRange(&mpTrafficManager->mArticulatedJointPool.mfMaxSwingVelocityDegrees, 0.0f, 360.0f);
        SetStep(&mpTrafficManager->mArticulatedJointPool.mfSwingAngleDegrees, 1.0f);
        SetStep(&mpTrafficManager->mArticulatedJointPool.mfMaxSwingVelocityDegrees, 1.0f);

        RegisterVariable(&mpTrafficManager->mArticulatedJointPool.mfTwistAngleDegrees,
                         "Max joint twist angle");
        RegisterVariable(&mpTrafficManager->mArticulatedJointPool.mfMaxTwistVelocityDegrees,
                         "Max joint twist velocity");
        SetRange(&mpTrafficManager->mArticulatedJointPool.mfTwistAngleDegrees, 0.0f, 360.0f);
        SetRange(&mpTrafficManager->mArticulatedJointPool.mfMaxTwistVelocityDegrees, 0.0f, 360.0f);
        SetStep(&mpTrafficManager->mArticulatedJointPool.mfTwistAngleDegrees, 1.0f);
        SetStep(&mpTrafficManager->mArticulatedJointPool.mfMaxTwistVelocityDegrees, 1.0f);

        RegisterVariable(&mpTrafficManager->mfJointSwingBreakVelocity,
                         "Joint swing break velocity");
        RegisterVariable(&mpTrafficManager->mfJointTwistBreakVelocity,
                         "Joint twist break velocity");
        RegisterVariable(&mpTrafficManager->mfJointLinearBreakMph,
                         "Joint linear break speed");
        SetStep(&mpTrafficManager->mfJointSwingBreakVelocity, 0.1f);
        SetStep(&mpTrafficManager->mfJointTwistBreakVelocity, 0.1f);
        SetStep(&mpTrafficManager->mfJointLinearBreakMph, 1.0f);

        RegisterVariable(&mbDrawTrafficAirRams, "Draw traffic air rams");
        RegisterVariable(&mfAirRamLengthScale, "Air ram rendering scale");
        SetStep(&mfAirRamLengthScale, 0.5f);
        RegisterVariable(&mbDrawDriverControls, "Draw driver controls");
        RegisterVariable(&gbAllowTrafficFreezing, "Allow traffic freezing");
    }

    // ========================================================================================
    // RenderWorld @0x82636628
    // ========================================================================================
    void PhysicalTrafficManagerDebugComponent::RenderWorld(
        CgsDev::Debug3DImmediateRender* lpDisplay)
    {

        if (mbDrawTrafficAirRams)
        {
            for (s32 liVehicle = mpTrafficManager->mUsedTrafficVehicles.GetFirstNonZeroBit();
                 liVehicle >= 0;
                 liVehicle = mpTrafficManager->mUsedTrafficVehicles.GetNextNonZeroBit(liVehicle))
            {
                const PhysicalTrafficVehicle* lpVehicle =
                    mpTrafficManager->GetTrafficVehicle(liVehicle);
                if (lpVehicle->IsFullyPhysical())
                {
                    const TrafficPhysics* lpTrafficPhysics = lpVehicle->GetFullTrafficPhysics();
                    for (s32 liAirRam = lpTrafficPhysics->mUsedAirRams.GetFirstNonZeroBit();
                         liAirRam >= 0;
                         liAirRam = lpTrafficPhysics->mUsedAirRams.GetNextNonZeroBit(liAirRam))
                    {
                        RenderAirRam(&lpTrafficPhysics->mAirRamEffect[liAirRam], lpTrafficPhysics,
                                     lpDisplay);
                    }
                }
            }
        }

        if (mbDrawDriverControls)
            RenderDriverControls(lpDisplay);
        if (mbDrawPhysicalTraffic)
            DrawPhysicalTraffic(lpDisplay);
        if (mbDrawSimpleTraffic)
            DrawSimpleTraffic(lpDisplay);
        if (mbDrawTrafficUsingBoxWorld)
            DrawTrafficUsingBoxWorldTests(lpDisplay);
        if (mbDrawCatchupTargets)
            DrawCatchupTargets(lpDisplay);
        if (mbDrawResetOnWaterHeight)
            DrawResetOnWaterHeight(lpDisplay);
    }

    // ========================================================================================
    // RenderAirRam @0x825EDAB8
    // ========================================================================================
    void PhysicalTrafficManagerDebugComponent::RenderAirRam(
        const VehiclePhysics::AirRamEffect* lpAirRam, const VehiclePhysics* lpVehicle,
        CgsDev::Debug3DImmediateRender* lpDisplay) const
    {
        CGS_ASSERT_AT(lpAirRam, "lpAirRam", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 562); // :562
        CGS_ASSERT_AT(lpVehicle, "lpVehicle", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 563); // :563
        CGS_ASSERT_AT(lpDisplay, "lpDisplay", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 564); // :564

        // DWARF locals (cpp:566..593); ARTIST loads the impulse and the position before the space test (0x825EDB5C / 0x825EDB70).
        Vector3 lAirRamPos = lpAirRam->mPosition;
        Vector3 lAirRamImpulse = lpAirRam->mImpulse;
        Matrix44Affine lVehicleTransform = lpVehicle->GetTransform();
        if (lpAirRam->meImpulseSpace == rw::physics::BODY_SPACE)
        {
            lAirRamImpulse = rw::math::vpu::TransformVector(lAirRamImpulse, lVehicleTransform);
        }
        else
        {
            CGS_ASSERT_AT(lpAirRam->meImpulseSpace == rw::physics::WORLD_SPACE,
                       "lpAirRam->meImpulseSpace == rw::physics::WORLD_SPACE", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 577); // :577
        }

        lAirRamPos = rw::math::vpu::TransformPoint(lAirRamPos, lVehicleTransform);
        if (rw::math::vpu::Magnitude(lAirRamImpulse) < 0.01f / mfAirRamLengthScale) // 0x82002138, :585
        {
            return;
        }

        Vector3 lAirRamDir = rw::math::vpu::Normalize(lAirRamImpulse);
        rw::RGBA lConeColour(180, 180, 255, 150);
        VecFloat lfConeLength = rw::math::vpu::Sqrt(rw::math::vpu::Magnitude(lAirRamImpulse)) * mfAirRamLengthScale;
        RenderCone(lAirRamPos, -lAirRamDir, lfConeLength, lConeColour, rw::math::vpu::DegToRad(8.0f), lpDisplay); // 0x82004C88 * 0x8208F5F4 (DEGREES_TO_RADIANS)
    }

    // ========================================================================================
    // RenderCone @0x825C9E90
    // ========================================================================================
    void PhysicalTrafficManagerDebugComponent::RenderCone(
        Vector3 lConeStart, Vector3 lConeDir, VecFloat lfConeLength,
        rw::RGBA lConeColour, VecFloat lfTheta,
        CgsDev::Debug3DImmediateRender* lpDisplay) const
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lConeStart), "IsValid( lConeStart )", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 618); // :618
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lConeDir), "IsValid( lConeDir )", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 619); // :619
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lfConeLength), "IsValid( lfConeLength )", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 620); // :620
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lfTheta), "IsValid( lfTheta )", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 621); // :621
        CGS_ASSERT_AT(lpDisplay, "lpDisplay", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 622); // :622

        // DWARF locals cpp:625..:640; the basis branch is :627.
        Vector3 lConeRight;
        Vector3 lConeUp;
        if (rw::math::vpu::Abs(rw::math::vpu::Dot(lConeDir, rw::math::vpu::GetVector3_YAxis())) < 0.9f) // 0x82005450
        {
            lConeRight = rw::math::vpu::Normalize(rw::math::vpu::Cross(lConeDir, rw::math::vpu::GetVector3_YAxis()));
            lConeUp = rw::math::vpu::Normalize(rw::math::vpu::Cross(lConeRight, lConeDir));
        }
        else
        {
            lConeUp = rw::math::vpu::Normalize(rw::math::vpu::Cross(rw::math::vpu::GetVector3_XAxis(), lConeDir));
            lConeRight = rw::math::vpu::Normalize(rw::math::vpu::Cross(lConeDir, lConeUp));
        }

        VecFloat lfTanTheta = rw::math::vpu::Tan(lfTheta);
        Vector3 lConeEnd = lConeDir * lfConeLength + lConeStart;
        Vector3 lConeEndPoints[4];
        lConeEndPoints[0] = lConeEnd + lConeUp * (lfConeLength * lfTanTheta);
        lConeEndPoints[1] = lConeEnd + lConeRight * (lfConeLength * lfTanTheta);
        lConeEndPoints[2] = lConeEnd - lConeUp * (lfConeLength * lfTanTheta);
        lConeEndPoints[3] = lConeEnd - lConeRight * (lfConeLength * lfTanTheta);

        lpDisplay->DrawTriangle(lConeStart, lConeEndPoints[1], lConeEndPoints[0], lConeColour);
        lpDisplay->DrawTriangle(lConeStart, lConeEndPoints[2], lConeEndPoints[1], lConeColour);
        lpDisplay->DrawTriangle(lConeStart, lConeEndPoints[3], lConeEndPoints[2], lConeColour);
        lpDisplay->DrawTriangle(lConeStart, lConeEndPoints[0], lConeEndPoints[3], lConeColour);
        lpDisplay->DrawQuad(lConeEndPoints[0], lConeEndPoints[1], lConeEndPoints[2], lConeEndPoints[3], lConeColour);
    }

    // ========================================================================================
    // RenderDriverControls @0x825EDD98
    // ========================================================================================
    void PhysicalTrafficManagerDebugComponent::RenderDriverControls(
        CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        CGS_ASSERT_AT(mpTrafficManager->mpaTrafficDrivers,
                   "mpTrafficManager->mpaTrafficDrivers", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 668); // :668

        // DWARF locals (cpp:670..676): liUsedTraffic, lpTrafficVehicle, lpControls. The driver is indexed directly:
        // ARTIST (0x825EDEE0..0x825EDF00) has the one GetTrafficVehicle assert (h:741, 0x825EDEC8) and no
        // GetTrafficDriver assert.
        for (s32 liUsedTraffic = mpTrafficManager->mUsedTrafficVehicles.GetFirstNonZeroBit();
             liUsedTraffic >= 0;
             liUsedTraffic = mpTrafficManager->mUsedTrafficVehicles.GetNextNonZeroBit(liUsedTraffic))
        {
            const PhysicalTrafficVehicle* const lpTrafficVehicle =
                mpTrafficManager->GetTrafficVehicle(liUsedTraffic);
            const BrnPlayerDriverControls* const lpControls =
                mpTrafficManager->mpaTrafficDrivers[liUsedTraffic].GetControls();
            RenderControls(lpTrafficVehicle->mpVehicleBody->GetPosition(), lpControls, lpDisplay);
        }
    }

    // ========================================================================================
    // ResetTrafficAboveWater @0x825EE4A0
    // ========================================================================================
    void PhysicalTrafficManagerDebugComponent::ResetTrafficAboveWater(void* lpThis)
    {
        PhysicalTrafficManagerDebugComponent* lpDebugComponent =
            static_cast<PhysicalTrafficManagerDebugComponent*>(lpThis);
        PhysicalTrafficManager* lpManager = lpDebugComponent->mpTrafficManager;
        s32 liFirstVehicle = lpManager->mUsedTrafficVehicles.GetFirstNonZeroBit();
        if (liFirstVehicle != -1)
        {
            PhysicalTrafficVehicle* lpTrafficVehicle = lpManager->GetTrafficVehicle(liFirstVehicle);
            SimpleVehiclePhysics* lpTrafficPhysics = lpTrafficVehicle->GetPhysics();
            Matrix44Affine lNewTransform = lpTrafficPhysics->GetGraphicsVehicleTransform();
            lNewTransform.wAxis = Vector3(3355.0f, 6.0f, -1378.8f);   // 0x820974E0 / 0x8208F9C4 / 0x820974DC
            lpTrafficPhysics->SetGraphicsVehicleTransform(lNewTransform);
        }
    }

    // ========================================================================================
    // DrawTrafficBox @0x8261C998
    // ========================================================================================
    void PhysicalTrafficManagerDebugComponent::DrawTrafficBox(
        const PhysicalTrafficVehicle* lpTrafficVehicle,
        CgsDev::Debug3DImmediateRender* lpDisplay, bool lbDrawWheels)
    {
        CGS_ASSERT_AT(lpTrafficVehicle != 0, "lpTrafficVehicle != NULL", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 485);
        CGS_ASSERT_AT(lpDisplay != 0, "lpDisplay != NULL", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 486);

        // DWARF locals (cpp:488..493): lSimpleTrafficBox, lBoxInf, lBoxSup, lpTrafficPhysics; lGraphicsTransform (:511).
        CgsGeometric::Box lSimpleTrafficBox;
        Vector3 lBoxInf;
        Vector3 lBoxSup;
        const SimpleVehiclePhysics* const lpTrafficPhysics = lpTrafficVehicle->GetPhysics();
        lpTrafficPhysics->GetSimpleVehicleBox(lSimpleTrafficBox);
        lBoxSup = lSimpleTrafficBox.GetDimensions();
        lBoxInf = -lBoxSup;
        lpDisplay->DrawBox(lBoxInf, lBoxSup, lSimpleTrafficBox.GetTransform(),
                           rw::RGBA(255, 255, 255, 255));

        Matrix44Affine lGraphicsTransform = lpTrafficPhysics->GetGraphicsVehicleTransform();
        // The arrow tip is one half-length plus 1.5 (0x820945DC, loaded at 0x8261CAA8) along the z axis.
        lpDisplay->DrawArrow(lGraphicsTransform.wAxis + lGraphicsTransform.zAxis * lpTrafficPhysics->GetHalfExtent().GetZ(),
                             lGraphicsTransform.wAxis + lGraphicsTransform.zAxis * (lpTrafficPhysics->GetHalfExtent().GetZ() + 1.5f),
                             rw::RGBA(255, 0, 0, 255));

        if (!lbDrawWheels)
            return;

        for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
        {
            // DWARF locals (cpp:525..529): leWheel, lpWheel, lWheelHalfExtents. The half extents are built with lane
            // inserts (0.15f = 0x82094574 at 0x8261CB30; ARTIST vrlimi128 0x8261CB74 / 0x8261CB7C / 0x8261CB80).
            const EVehicleDrivenWheel leWheel = static_cast<EVehicleDrivenWheel>(liWheel);
            const Wheel* const lpWheel = lpTrafficPhysics->GetWheel(leWheel);
            Vector3 lWheelHalfExtents;
            lWheelHalfExtents.GetX() = 0.15f; // 0x82094574
            lWheelHalfExtents.GetY() = lpWheel->GetRadius();
            lWheelHalfExtents.GetZ() = lpWheel->GetRadius();
            lpDisplay->DrawBox(-lWheelHalfExtents, lWheelHalfExtents,
                               lpTrafficPhysics->GetWheelsWorldTransfrom(leWheel, false),
                               rw::RGBA(0, 0, 255, 255));
        }
    }

    // ========================================================================================
    // DrawSimpleTraffic @0x8262C3E8
    // ========================================================================================
    void PhysicalTrafficManagerDebugComponent::DrawSimpleTraffic(
        CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        for (s32 liTraffic = mpTrafficManager->mUsedTrafficVehicles.GetFirstNonZeroBit();
             liTraffic >= 0;
             liTraffic = mpTrafficManager->mUsedTrafficVehicles.GetNextNonZeroBit(liTraffic))
        {
            const PhysicalTrafficVehicle* const lpTrafficVehicle =
                mpTrafficManager->GetTrafficVehicle(liTraffic);
            if (lpTrafficVehicle->IsSimple())
                DrawTrafficBox(lpTrafficVehicle, lpDisplay, true);
        }
    }

    // ========================================================================================
    // DrawTrafficUsingBoxWorldTests @0x8262C730
    // ========================================================================================
    void PhysicalTrafficManagerDebugComponent::DrawTrafficUsingBoxWorldTests(
        CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        for (s32 liTraffic = mpTrafficManager->mUsedTrafficVehicles.GetFirstNonZeroBit();
             liTraffic >= 0;
             liTraffic = mpTrafficManager->mUsedTrafficVehicles.GetNextNonZeroBit(liTraffic))
        {
            const PhysicalTrafficVehicle* const lpTrafficVehicle =
                mpTrafficManager->GetTrafficVehicle(liTraffic);
            if (lpTrafficVehicle->mbUsingBoxWithWorld)
                DrawTrafficBox(lpTrafficVehicle, lpDisplay, false);
        }
    }

    // ========================================================================================
    // DrawPhysicalTraffic @0x825ED508 (named ARTIST export hole)
    // ========================================================================================
    void PhysicalTrafficManagerDebugComponent::DrawPhysicalTraffic(
        CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        CGS_ASSERT_AT(lpDisplay != 0, "lpDisplay != NULL", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 319);
        for (s32 liTraffic = mpTrafficManager->mUsedTrafficVehicles.GetFirstNonZeroBit();
             liTraffic >= 0;
             liTraffic = mpTrafficManager->mUsedTrafficVehicles.GetNextNonZeroBit(liTraffic))
        {
            const PhysicalTrafficVehicle* lpTrafficVehicle = mpTrafficManager->GetTrafficVehicle(liTraffic);
            const SimpleVehiclePhysics* lpTrafficPhysics = lpTrafficVehicle->GetPhysics();

            Matrix44Affine lGraphicsTransform = lpTrafficPhysics->GetGraphicsVehicleTransform();

            rw::RGBA lCarColour(255, 255, 255, 255);
            if (lpTrafficPhysics->IsFrozen()) // :337
            {
                lCarColour = rw::RGBA(0, 0, 255, 255);
            }

            lpDisplay->DrawBox(-lpTrafficPhysics->GetHalfExtent(), lpTrafficPhysics->GetHalfExtent(), lGraphicsTransform, lCarColour);

            {
                const f32 kfArrowLength = 1.5f; // 0x820945DC
                lpDisplay->DrawArrow(lGraphicsTransform.Pos() + lGraphicsTransform.At() * lpTrafficPhysics->GetHalfExtent().GetZ(),
                                     lGraphicsTransform.Pos() + lGraphicsTransform.At() * (lpTrafficPhysics->GetHalfExtent().GetZ() + kfArrowLength),
                                     rw::RGBA(255, 0, 0, 255));
            }

            for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
            {
                EVehicleDrivenWheel leWheel = static_cast<EVehicleDrivenWheel>(liWheel);
                const Wheel* lpWheel = lpTrafficPhysics->GetWheel(leWheel);
                Vector3 lWheelHalfExtents;
                static f32 sfWheelBoxX = 0.15f; // 0x82F2A510
                lWheelHalfExtents.GetX() = sfWheelBoxX;
                lWheelHalfExtents.GetY() = lpWheel->GetRadius();
                lWheelHalfExtents.GetZ() = lpWheel->GetRadius();
                lpDisplay->DrawBox(-lWheelHalfExtents, lWheelHalfExtents,
                                   lpTrafficPhysics->GetWheelsWorldTransfrom(leWheel, false),
                                   rw::RGBA(0, 0, 255, 255));
            }

            if (mbDrawJoints
                && lpTrafficVehicle->meArticulatedVehicleType == PhysicalTrafficVehicle::E_ARTICULATE_VEHICLE_CAB
                && lpTrafficVehicle->HasNonBrokenJoint())
            {
                s32 liJointIndex = lpTrafficVehicle->miJointIndex;
                const ArticulatedJoint* lpJoint = mpTrafficManager->mArticulatedJointPool.GetJoint(liJointIndex);
                lpDisplay->DrawAxis(rw::math::vpu::Mult(lpJoint->GetParentToJointTransform(), lpTrafficPhysics->GetTransform()));
            }
        }
    }

    // ========================================================================================
    // DrawCatchupTargets @0x825ED0C0
    // ========================================================================================
    void PhysicalTrafficManagerDebugComponent::DrawCatchupTargets(
        CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        CGS_ASSERT_AT(lpDisplay != 0, "lpDisplay != NULL", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGERDEBUGCOMPONENT_FILE, 267);
        for (s32 liTraffic = mpTrafficManager->mUsedTrafficVehicles.GetFirstNonZeroBit();
             liTraffic >= 0;
             liTraffic = mpTrafficManager->mUsedTrafficVehicles.GetNextNonZeroBit(liTraffic))
        {
            const PhysicalTrafficVehicle* lpTrafficVehicle = mpTrafficManager->GetTrafficVehicle(liTraffic);
            const VehicleDriver* lpVehicleDriver = mpTrafficManager->GetTrafficDriver(liTraffic);
            const SimpleVehiclePhysics* lpTrafficPhysics = lpTrafficVehicle->GetPhysics();
            if (lpVehicleDriver->GetNumInterpSteps() > 0)
            {
                // The target's origin is moved from the centre of mass to the graphics origin (ARTIST 0x825ED2C0..0x825ED2F0).
                Matrix44Affine lTargetTransform = lpVehicleDriver->GetCatchupTargetTransform();
                Vector3 lComOffset = lpTrafficPhysics->GetSimpleAttribs()->mCOMOffset;
                Vector3 lHalfExtent = lpTrafficPhysics->GetHalfExtent();
                lTargetTransform.Pos() -= lTargetTransform.Right() * lComOffset.GetX()
                                        + lTargetTransform.Up() * lComOffset.GetY()
                                        + lTargetTransform.At() * lComOffset.GetZ();
                lpDisplay->DrawBox(-lHalfExtent, lHalfExtent, lTargetTransform, rw::RGBA(255, 255, 255, 255));
                lpDisplay->DrawArrow(lpTrafficPhysics->GetGraphicsVehicleTransform().Pos(), lTargetTransform.Pos(),
                                     rw::RGBA(255, 255, 255, 255));
            }
        }
    }

    // ========================================================================================
    // DrawResetOnWaterHeight @0x825EE0F8
    // ========================================================================================
    void PhysicalTrafficManagerDebugComponent::DrawResetOnWaterHeight(
        CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        for (s32 liTraffic = mpTrafficManager->mUsedTrafficVehicles.GetFirstNonZeroBit();
             liTraffic >= 0;
             liTraffic = mpTrafficManager->mUsedTrafficVehicles.GetNextNonZeroBit(liTraffic))
        {
            // DWARF locals (cpp:789..801): liTraffic, lpTrafficVehicle, lpTrafficPhysics, lLineStart, lLineEnd.
            // Both lines start at the graphics transform's position (ARTIST 0x825EE238: one call); the start's y is
            // the traffic vehicle's lowest point (lane insert 0x825EE270), the end drops from it by
            // KVF_RESET_ON_WATER_HEIGHT (0x82FB92D0, 0x825EE280).
            PhysicalTrafficVehicle* const lpTrafficVehicle = mpTrafficManager->GetTrafficVehicle(liTraffic);
            SimpleVehiclePhysics* const lpTrafficPhysics = lpTrafficVehicle->mpVehicleBody;
            Vector3 lLineStart = lpTrafficPhysics->GetGraphicsVehicleTransform().Pos();
            Vector3 lLineEnd = lLineStart;
            lLineStart.GetY() = mpTrafficManager->mavfLowestPointWorldSpace[liTraffic];
            lLineEnd.GetY() = lLineStart.GetY() - KVF_RESET_ON_WATER_HEIGHT;
            lpDisplay->DrawArrow(lLineStart, lLineEnd, rw::RGBA(255, 255, 255, 255));
            lpDisplay->DrawSphere(lLineStart, 0.1f, rw::RGBA(255, 255, 255, 255)); // 0x82004014
        }
    }
}
}
