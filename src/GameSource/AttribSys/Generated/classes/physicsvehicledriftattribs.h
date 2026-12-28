#pragma once

// Attrib::Gen::physicsvehicledriftattribs — generated AttribSys class (physics vehicle
// drift attributes). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::physicsvehicledriftattribs::physicsvehicledriftattribs @ 0x825BE020
//
// The X360 build inlines the generated accessor / `using Instance::…` API away, so the
// constructor is the only physicsvehicledriftattribs function in the ledger — this is
// therefore a minimal, X360-faithful recon (class identity + ctor), same generated-ctor
// pattern as physicsvehiclebaseattribs/debrisparams/surfacelist. Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "BrnCommonTypes.h"   // Vector3 (the layout block's RwVector3 members)

namespace Attrib
{
namespace Gen
{
    class physicsvehicledriftattribs : private Instance
    {
    public:
        explicit physicsvehicledriftattribs(Collection* lpCollection = 0, void* lpOwner = 0);

        // DWARF physicsvehicledriftattribs.h:75..:313 (the generated accessors, one `const T& Name() const` per attribute) over the
        // class layout block: the RwVector3 members first, then the 4-byte members, each group in reverse-alphabetical
        // order as the schema lays them out (0xA0 bytes, the DefaultDataArea size). Offsets checked against
        // the loads of ARTIST VehicleAttribs::SetupAttribs 0x825F4CD8.
        struct _LayoutStruct
        {
            Vector3  DriftScaleToYawTorque;               // +0x00
            f32      WheelSlip;                           // +0x10
            f32      TimeToCapScale;                      // +0x14
            f32      TimeForNaturalDrift;                 // +0x18
            f32      SteeringDriftScaleFactor;            // +0x1C
            f32      SideForcePeakDriftAngle;             // +0x20
            f32      SideForceMagnitude;                  // +0x24
            f32      SideForceDriftSpeedCutOff;           // +0x28
            f32      SideForceDriftAngleCutOff;           // +0x2C
            f32      SideForceDirftScaleCutOff;           // +0x30
            f32      NeutralTimeToReduceDrift;            // +0x34
            f32      NaturalYawTorqueCutOffAngle;         // +0x38
            f32      NaturalYawTorque;                    // +0x3C
            f32      NaturalDriftTimeToReachBaseSlip;     // +0x40
            f32      NaturalDriftStartSlip;               // +0x44
            f32      NaturalDriftScaleDecay;              // +0x48
            f32      MinSpeedForDrift;                    // +0x4C
            f32      InitialDriftPushTime;                // +0x50
            f32      InitialDriftPushScaleLimit;          // +0x54
            f32      InitialDriftPushDynamicInc;          // +0x58
            f32      InitialDriftPushBaseInc;             // +0x5C
            f32      GripFromSteering;                    // +0x60
            f32      GripFromGasLetOff;                   // +0x64
            f32      GripFromBrake;                       // +0x68
            f32      GasDriftScaleFactor;                 // +0x6C
            f32      ForcedDriftTimeToReachBaseSlip;      // +0x70
            f32      ForcedDriftStartSlip;                // +0x74
            f32      DriftTorqueFallOff;                  // +0x78
            f32      DriftSidewaysDamping;                // +0x7C
            f32      DriftMaxAngle;                       // +0x80
            f32      DriftAngularDamping;                 // +0x84
            f32      CounterSteeringDriftScaleFactor;     // +0x88
            f32      CappedScale;                         // +0x8C
            f32      BrakingDriftScaleFactor;             // +0x90
            f32      BaseCounterSteeringDriftScaleFactor; // +0x94
        };

        const f32&     BaseCounterSteeringDriftScaleFactor() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->BaseCounterSteeringDriftScaleFactor; }   // h:75
        const f32&     BrakingDriftScaleFactor() const             { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->BrakingDriftScaleFactor; }   // h:82
        const f32&     CappedScale() const                         { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->CappedScale; }   // h:89
        const f32&     CounterSteeringDriftScaleFactor() const     { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->CounterSteeringDriftScaleFactor; }   // h:96
        const f32&     DriftAngularDamping() const                 { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DriftAngularDamping; }   // h:103
        const f32&     DriftMaxAngle() const                       { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DriftMaxAngle; }   // h:110
        const Vector3& DriftScaleToYawTorque() const               { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DriftScaleToYawTorque; }   // h:117
        const f32&     DriftSidewaysDamping() const                { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DriftSidewaysDamping; }   // h:124
        const f32&     DriftTorqueFallOff() const                  { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DriftTorqueFallOff; }   // h:131
        const f32&     ForcedDriftStartSlip() const                { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->ForcedDriftStartSlip; }   // h:138
        const f32&     ForcedDriftTimeToReachBaseSlip() const      { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->ForcedDriftTimeToReachBaseSlip; }   // h:145
        const f32&     GasDriftScaleFactor() const                 { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GasDriftScaleFactor; }   // h:152
        const f32&     GripFromBrake() const                       { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GripFromBrake; }   // h:159
        const f32&     GripFromGasLetOff() const                   { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GripFromGasLetOff; }   // h:166
        const f32&     GripFromSteering() const                    { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GripFromSteering; }   // h:173
        const f32&     InitialDriftPushBaseInc() const             { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->InitialDriftPushBaseInc; }   // h:180
        const f32&     InitialDriftPushDynamicInc() const          { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->InitialDriftPushDynamicInc; }   // h:187
        const f32&     InitialDriftPushScaleLimit() const          { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->InitialDriftPushScaleLimit; }   // h:194
        const f32&     InitialDriftPushTime() const                { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->InitialDriftPushTime; }   // h:201
        const f32&     MinSpeedForDrift() const                    { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MinSpeedForDrift; }   // h:208
        const f32&     NaturalDriftScaleDecay() const              { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->NaturalDriftScaleDecay; }   // h:215
        const f32&     NaturalDriftStartSlip() const               { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->NaturalDriftStartSlip; }   // h:222
        const f32&     NaturalDriftTimeToReachBaseSlip() const     { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->NaturalDriftTimeToReachBaseSlip; }   // h:229
        const f32&     NaturalYawTorque() const                    { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->NaturalYawTorque; }   // h:236
        const f32&     NaturalYawTorqueCutOffAngle() const         { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->NaturalYawTorqueCutOffAngle; }   // h:243
        const f32&     NeutralTimeToReduceDrift() const            { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->NeutralTimeToReduceDrift; }   // h:250
        const f32&     SideForceDirftScaleCutOff() const           { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SideForceDirftScaleCutOff; }   // h:257
        const f32&     SideForceDriftAngleCutOff() const           { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SideForceDriftAngleCutOff; }   // h:264
        const f32&     SideForceDriftSpeedCutOff() const           { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SideForceDriftSpeedCutOff; }   // h:271
        const f32&     SideForceMagnitude() const                  { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SideForceMagnitude; }   // h:278
        const f32&     SideForcePeakDriftAngle() const             { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SideForcePeakDriftAngle; }   // h:285
        const f32&     SteeringDriftScaleFactor() const            { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SteeringDriftScaleFactor; }   // h:292
        const f32&     TimeForNaturalDrift() const                 { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->TimeForNaturalDrift; }   // h:299
        const f32&     TimeToCapScale() const                      { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->TimeToCapScale; }   // h:306
        const f32&     WheelSlip() const                           { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->WheelSlip; }   // h:313

        // Re-exposed from the private Instance base (attribs-data wave, 2026-08-09): the X360
        // consumer (VehicleAttribs::SetupAttribs @0x825F4CD8) reads the record through
        // `lwz +4` == mpAttributeData, which is what GetLayoutPointer returns.
        using Instance::GetLayoutPointer;

    };

    CGS_STATIC_ASSERT((sizeof(physicsvehicledriftattribs::_LayoutStruct) == 0xA0),
                      "physicsvehicledriftattribs serialised layout must remain 0xA0 bytes");

    // Chain the Instance ctor, assert the collection's class is
    // ClassName::physicsvehicledriftattribs, then give the instance a default data area
    // (0xA0 bytes) if construction left it without one.
    inline physicsvehicledriftattribs::physicsvehicledriftattribs(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_PHYSICSVEHICLEDRIFTATTRIBS_CLASS = 0x3F9370FCF8D767ACULL; // ARTIST 0x825BE04C
        if (GetClass() != KU_PHYSICSVEHICLEDRIFTATTRIBS_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_PHYSICSVEHICLEDRIFTATTRIBS_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0xA0u);
    }
}
}
