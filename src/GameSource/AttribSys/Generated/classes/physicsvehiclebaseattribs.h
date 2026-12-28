#pragma once

// Attrib::Gen::physicsvehiclebaseattribs — generated AttribSys class (base physics
// vehicle attributes schema). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::physicsvehiclebaseattribs::physicsvehiclebaseattribs @ 0x825BD968
//
// The X360 build inlines the generated accessor / `using Instance::…` API away, so the
// constructor is the only physicsvehiclebaseattribs function in the ledger — this is
// therefore a minimal, X360-faithful recon (class identity + ctor), same generated-ctor
// pattern as debrisparams/surfacelist. Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "BrnCommonTypes.h"   // Vector3 (the layout block's RwVector3 members)

namespace Attrib
{
namespace Gen
{
    class physicsvehiclebaseattribs : private Instance
    {
    public:
        explicit physicsvehiclebaseattribs(Collection* lpCollection = 0, void* lpOwner = 0);

        // DWARF physicsvehiclebaseattribs.h:75..:523 (the generated accessors, one `const T& Name() const` per attribute) over the
        // class layout block: the RwVector3 members first, then the 4-byte members, each group in reverse-alphabetical
        // order as the schema lays them out (0x140 bytes, the DefaultDataArea size). Offsets checked against
        // the loads of ARTIST VehicleAttribs::SetupAttribs 0x825F4CD8.
        struct _LayoutStruct
        {
            Vector3  RearRightWheelPosition;              // +0x00
            Vector3  FrontRightWheelPosition;             // +0x10
            Vector3  CoMOffset;                           // +0x20
            Vector3  BrakeScaleToFactor;                  // +0x30
            f32      YawDampingOnTakeOff;                 // +0x40
            f32      TractionLineLength;                  // +0x44
            f32      TimeForFullBrake;                    // +0x48
            f32      SurfaceRoughnessFactor;              // +0x4C
            f32      SurfaceRearGripFactor;               // +0x50
            f32      SurfaceFrontGripFactor;              // +0x54
            f32      SurfaceDragFactor;                   // +0x58
            f32      RollLimitOnTakeOff;                  // +0x5C
            f32      RollDampingOnTakeOff;                // +0x60
            f32      RearWheelMass;                       // +0x64
            f32      RearTireStaticFrictionCoefficient;   // +0x68
            f32      RearTireLongForceBias;               // +0x6C
            f32      RearTireDynamicFrictionCoefficient;  // +0x70
            f32      RearTireAdhesiveLimit;               // +0x74
            f32      RearLongGripCurvePeakSlipRatio;      // +0x78
            f32      RearLongGripCurvePeakCoefficient;    // +0x7C
            f32      RearLongGripCurveFloorSlipRatio;     // +0x80
            f32      RearLongGripCurveFallCoefficient;    // +0x84
            f32      RearLatGripCurvePeakSlipRatio;       // +0x88
            f32      RearLatGripCurvePeakCoefficient;     // +0x8C
            f32      RearLatGripCurveFloorSlipRatio;      // +0x90
            f32      RearLatGripCurveFallCoefficient;     // +0x94
            f32      RearLatGripCurveDriftPeakSlipRatio;  // +0x98
            f32      PowerToRear;                         // +0x9C
            f32      PowerToFront;                        // +0xA0
            f32      PitchDampingOnTakeOff;               // +0xA4
            f32      MaxSpeed;                            // +0xA8
            f32      MagicBrakeFactorTurning;             // +0xAC
            f32      MagicBrakeFactorStraightLine;        // +0xB0
            f32      LowSpeedTyreFrictionTractionControl; // +0xB4
            f32      LowSpeedThrottleTractionControl;     // +0xB8
            f32      LowSpeedDrivingSpeed;                // +0xBC
            f32      LockBrakeScale;                      // +0xC0
            f32      LinearDrag;                          // +0xC4
            f32      HighSpeedAngularDamping;             // +0xC8
            f32      FrontWheelMass;                      // +0xCC
            f32      FrontTireStaticFrictionCoefficient;  // +0xD0
            f32      FrontTireLongForceBias;              // +0xD4
            f32      FrontTireDynamicFrictionCoefficient; // +0xD8
            f32      FrontTireAdhesiveLimit;              // +0xDC
            f32      FrontLongGripCurvePeakSlipRatio;     // +0xE0
            f32      FrontLongGripCurvePeakCoefficient;   // +0xE4
            f32      FrontLongGripCurveFloorSlipRatio;    // +0xE8
            f32      FrontLongGripCurveFallCoefficient;   // +0xEC
            f32      FrontLatGripCurvePeakSlipRatio;      // +0xF0
            f32      FrontLatGripCurvePeakCoefficient;    // +0xF4
            f32      FrontLatGripCurveFloorSlipRatio;     // +0xF8
            f32      FrontLatGripCurveFallCoefficient;    // +0xFC
            f32      FrontLatGripCurveDriftPeakSlipRatio; // +0x100
            f32      DrivingMass;                         // +0x104
            f32      DriveTimeDeformLimitX;               // +0x108
            f32      DriveTimeDeformLimitPosZ;            // +0x10C
            f32      DriveTimeDeformLimitNegZ;            // +0x110
            f32      DriveTimeDeformLimitNegY;            // +0x114
            f32      DownForceZOffset;                    // +0x118
            f32      DownForce;                           // +0x11C
            f32      CrashExtraYawVelocityFactor;         // +0x120
            f32      CrashExtraRollVelocityFactor;        // +0x124
            f32      CrashExtraPitchVelocityFactor;       // +0x128
            f32      CrashExtraLinearVelocityFactor;      // +0x12C
            f32      AngularDrag;                         // +0x130
        };

        const f32&     AngularDrag() const                         { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->AngularDrag; }   // h:75
        const Vector3& BrakeScaleToFactor() const                  { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->BrakeScaleToFactor; }   // h:82
        const Vector3& CoMOffset() const                           { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->CoMOffset; }   // h:89
        const f32&     CrashExtraLinearVelocityFactor() const      { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->CrashExtraLinearVelocityFactor; }   // h:96
        const f32&     CrashExtraPitchVelocityFactor() const       { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->CrashExtraPitchVelocityFactor; }   // h:103
        const f32&     CrashExtraRollVelocityFactor() const        { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->CrashExtraRollVelocityFactor; }   // h:110
        const f32&     CrashExtraYawVelocityFactor() const         { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->CrashExtraYawVelocityFactor; }   // h:117
        const f32&     DownForce() const                           { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DownForce; }   // h:124
        const f32&     DownForceZOffset() const                    { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DownForceZOffset; }   // h:131
        const f32&     DriveTimeDeformLimitNegY() const            { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DriveTimeDeformLimitNegY; }   // h:138
        const f32&     DriveTimeDeformLimitNegZ() const            { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DriveTimeDeformLimitNegZ; }   // h:145
        const f32&     DriveTimeDeformLimitPosZ() const            { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DriveTimeDeformLimitPosZ; }   // h:152
        const f32&     DriveTimeDeformLimitX() const               { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DriveTimeDeformLimitX; }   // h:159
        const f32&     DrivingMass() const                         { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DrivingMass; }   // h:166
        const f32&     FrontLatGripCurveDriftPeakSlipRatio() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontLatGripCurveDriftPeakSlipRatio; }   // h:173
        const f32&     FrontLatGripCurveFallCoefficient() const    { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontLatGripCurveFallCoefficient; }   // h:180
        const f32&     FrontLatGripCurveFloorSlipRatio() const     { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontLatGripCurveFloorSlipRatio; }   // h:187
        const f32&     FrontLatGripCurvePeakCoefficient() const    { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontLatGripCurvePeakCoefficient; }   // h:194
        const f32&     FrontLatGripCurvePeakSlipRatio() const      { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontLatGripCurvePeakSlipRatio; }   // h:201
        const f32&     FrontLongGripCurveFallCoefficient() const   { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontLongGripCurveFallCoefficient; }   // h:208
        const f32&     FrontLongGripCurveFloorSlipRatio() const    { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontLongGripCurveFloorSlipRatio; }   // h:215
        const f32&     FrontLongGripCurvePeakCoefficient() const   { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontLongGripCurvePeakCoefficient; }   // h:222
        const f32&     FrontLongGripCurvePeakSlipRatio() const     { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontLongGripCurvePeakSlipRatio; }   // h:229
        const Vector3& FrontRightWheelPosition() const             { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontRightWheelPosition; }   // h:236
        const f32&     FrontTireAdhesiveLimit() const              { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontTireAdhesiveLimit; }   // h:243
        const f32&     FrontTireDynamicFrictionCoefficient() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontTireDynamicFrictionCoefficient; }   // h:250
        const f32&     FrontTireLongForceBias() const              { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontTireLongForceBias; }   // h:257
        const f32&     FrontTireStaticFrictionCoefficient() const  { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontTireStaticFrictionCoefficient; }   // h:264
        const f32&     FrontWheelMass() const                      { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontWheelMass; }   // h:271
        const f32&     HighSpeedAngularDamping() const             { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->HighSpeedAngularDamping; }   // h:278
        const f32&     LinearDrag() const                          { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LinearDrag; }   // h:285
        const f32&     LockBrakeScale() const                      { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LockBrakeScale; }   // h:292
        const f32&     LowSpeedDrivingSpeed() const                { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LowSpeedDrivingSpeed; }   // h:299
        const f32&     LowSpeedThrottleTractionControl() const     { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LowSpeedThrottleTractionControl; }   // h:306
        const f32&     LowSpeedTyreFrictionTractionControl() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LowSpeedTyreFrictionTractionControl; }   // h:313
        const f32&     MagicBrakeFactorStraightLine() const        { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MagicBrakeFactorStraightLine; }   // h:320
        const f32&     MagicBrakeFactorTurning() const             { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MagicBrakeFactorTurning; }   // h:327
        const f32&     MaxSpeed() const                            { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MaxSpeed; }   // h:334
        const f32&     PitchDampingOnTakeOff() const               { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->PitchDampingOnTakeOff; }   // h:341
        const f32&     PowerToFront() const                        { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->PowerToFront; }   // h:348
        const f32&     PowerToRear() const                         { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->PowerToRear; }   // h:355
        const f32&     RearLatGripCurveDriftPeakSlipRatio() const  { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearLatGripCurveDriftPeakSlipRatio; }   // h:362
        const f32&     RearLatGripCurveFallCoefficient() const     { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearLatGripCurveFallCoefficient; }   // h:369
        const f32&     RearLatGripCurveFloorSlipRatio() const      { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearLatGripCurveFloorSlipRatio; }   // h:376
        const f32&     RearLatGripCurvePeakCoefficient() const     { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearLatGripCurvePeakCoefficient; }   // h:383
        const f32&     RearLatGripCurvePeakSlipRatio() const       { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearLatGripCurvePeakSlipRatio; }   // h:390
        const f32&     RearLongGripCurveFallCoefficient() const    { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearLongGripCurveFallCoefficient; }   // h:397
        const f32&     RearLongGripCurveFloorSlipRatio() const     { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearLongGripCurveFloorSlipRatio; }   // h:404
        const f32&     RearLongGripCurvePeakCoefficient() const    { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearLongGripCurvePeakCoefficient; }   // h:411
        const f32&     RearLongGripCurvePeakSlipRatio() const      { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearLongGripCurvePeakSlipRatio; }   // h:418
        const Vector3& RearRightWheelPosition() const              { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearRightWheelPosition; }   // h:425
        const f32&     RearTireAdhesiveLimit() const               { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearTireAdhesiveLimit; }   // h:432
        const f32&     RearTireDynamicFrictionCoefficient() const  { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearTireDynamicFrictionCoefficient; }   // h:439
        const f32&     RearTireLongForceBias() const               { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearTireLongForceBias; }   // h:446
        const f32&     RearTireStaticFrictionCoefficient() const   { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearTireStaticFrictionCoefficient; }   // h:453
        const f32&     RearWheelMass() const                       { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearWheelMass; }   // h:460
        const f32&     RollDampingOnTakeOff() const                { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RollDampingOnTakeOff; }   // h:467
        const f32&     RollLimitOnTakeOff() const                  { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RollLimitOnTakeOff; }   // h:474
        const f32&     SurfaceDragFactor() const                   { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SurfaceDragFactor; }   // h:481
        const f32&     SurfaceFrontGripFactor() const              { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SurfaceFrontGripFactor; }   // h:488
        const f32&     SurfaceRearGripFactor() const               { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SurfaceRearGripFactor; }   // h:495
        const f32&     SurfaceRoughnessFactor() const              { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SurfaceRoughnessFactor; }   // h:502
        const f32&     TimeForFullBrake() const                    { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->TimeForFullBrake; }   // h:509
        const f32&     TractionLineLength() const                  { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->TractionLineLength; }   // h:516
        const f32&     YawDampingOnTakeOff() const                 { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->YawDampingOnTakeOff; }   // h:523

        // Re-exposed from the private Instance base (attribs-setup wave, 2026-08-09): the X360
        // consumers (SimpleVehicleAttribs::SetupAttribs @0x825E6778, the tire scatters) read the
        // record through `lwz +4` == mpAttributeData, which is what GetLayoutPointer returns.
        using Instance::GetLayoutPointer;

    };

    CGS_STATIC_ASSERT((sizeof(physicsvehiclebaseattribs::_LayoutStruct) == 0x140),
                      "physicsvehiclebaseattribs serialised layout must remain 0x140 bytes");

    // Chain the Instance ctor, assert the collection's class is
    // ClassName::physicsvehiclebaseattribs, then give the instance a default data area
    // (0x140 bytes) if needed. ARTIST 0x825BD994 constructs the full key 0xF79C545E141DFFA6.
    inline physicsvehiclebaseattribs::physicsvehiclebaseattribs(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_PHYSICSVEHICLEBASEATTRIBS_CLASS = 0xF79C545E141DFFA6ULL; // ARTIST 0x825BD994
        if (GetClass() != KU_PHYSICSVEHICLEBASEATTRIBS_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_PHYSICSVEHICLEBASEATTRIBS_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x140u);
    }
}
}
