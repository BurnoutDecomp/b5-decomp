#pragma once

// Attrib::Gen::physicsvehiclesteeringattribs — generated AttribSys class (vehicle
// steering attributes schema). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::physicsvehiclesteeringattribs::physicsvehiclesteeringattribs @ 0x825BDE28
//
// The X360 build inlines the generated accessor / `using Instance::…` API away, so the
// constructor is the only physicsvehiclesteeringattribs function in the ledger — this is
// therefore a minimal, X360-faithful recon (class identity + ctor), same generated-ctor
// pattern as physicsvehiclebaseattribs/debrisparams/surfacelist. Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "BrnCommonTypes.h"   // Vector3 (the layout block's RwVector3 members)

namespace Attrib
{
namespace Gen
{
    class physicsvehiclesteeringattribs : private Instance
    {
    public:
        explicit physicsvehiclesteeringattribs(Collection* lpCollection = 0, void* lpOwner = 0);

        // DWARF physicsvehiclesteeringattribs.h:75..:166 (the generated accessors, one `const T& Name() const` per attribute) over the
        // class layout block: the RwVector3 members first, then the 4-byte members, each group in reverse-alphabetical
        // order as the schema lays them out (0x38 bytes, the DefaultDataArea size). Offsets checked against
        // the loads of ARTIST VehicleAttribs::SetupAttribs 0x825F4CD8.
        struct _LayoutStruct
        {
            f32      TimeForLock;                    // +0x00
            f32      StraightReactionBias;           // +0x04
            f32      SpeedForMinAngle;               // +0x08
            f32      SpeedForMaxAngle;               // +0x0C
            f32      MinAngle;                       // +0x10
            f32      MaxAngle;                       // +0x14
            f32      AiPidCoefficientP;              // +0x18
            f32      AiPidCoefficientI;              // +0x1C
            f32      AiPidCoefficientDriftP;         // +0x20
            f32      AiPidCoefficientDriftI;         // +0x24
            f32      AiPidCoefficientDriftD;         // +0x28
            f32      AiPidCoefficientD;              // +0x2C
            f32      AiMinLookAheadDistanceForDrift; // +0x30
            f32      AiLookAheadTimeForDrift;        // +0x34
        };

        const f32&     AiLookAheadTimeForDrift() const        { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->AiLookAheadTimeForDrift; }   // h:75
        const f32&     AiMinLookAheadDistanceForDrift() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->AiMinLookAheadDistanceForDrift; }   // h:82
        const f32&     AiPidCoefficientD() const              { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->AiPidCoefficientD; }   // h:89
        const f32&     AiPidCoefficientDriftD() const         { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->AiPidCoefficientDriftD; }   // h:96
        const f32&     AiPidCoefficientDriftI() const         { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->AiPidCoefficientDriftI; }   // h:103
        const f32&     AiPidCoefficientDriftP() const         { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->AiPidCoefficientDriftP; }   // h:110
        const f32&     AiPidCoefficientI() const              { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->AiPidCoefficientI; }   // h:117
        const f32&     AiPidCoefficientP() const              { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->AiPidCoefficientP; }   // h:124
        const f32&     MaxAngle() const                       { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MaxAngle; }   // h:131
        const f32&     MinAngle() const                       { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MinAngle; }   // h:138
        const f32&     SpeedForMaxAngle() const               { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SpeedForMaxAngle; }   // h:145
        const f32&     SpeedForMinAngle() const               { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SpeedForMinAngle; }   // h:152
        const f32&     StraightReactionBias() const           { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->StraightReactionBias; }   // h:159
        const f32&     TimeForLock() const                    { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->TimeForLock; }   // h:166

        // Re-exposed from the private Instance base (attribs-data wave, 2026-08-09): the X360
        // consumer (VehicleAttribs::SetupAttribs @0x825F4CD8) reads the record through
        // `lwz +4` == mpAttributeData, which is what GetLayoutPointer returns.
        using Instance::GetLayoutPointer;

    private:

        // ARTIST AIDriver::ResetAttribSysValues 0x8278B324 / 0x8278B32C reads +0x34 (AiLookAheadTimeForDrift) and
        // +0x30 (AiMinLookAheadDistanceForDrift) of this record through the accessors above.
    };

    CGS_STATIC_ASSERT((sizeof(physicsvehiclesteeringattribs::_LayoutStruct) == 0x38),
                      "physicsvehiclesteeringattribs serialised layout must remain 0x38 bytes");

    // Chain the Instance ctor, assert the collection's class is
    // ClassName::physicsvehiclesteeringattribs, then give the instance a default data area
    // (0x38 bytes) if construction left it without one.
    inline physicsvehiclesteeringattribs::physicsvehiclesteeringattribs(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_PHYSICSVEHICLESTEERINGATTRIBS_CLASS = 0x43462C59212A23CCULL; // ARTIST 0x825BDE54
        if (GetClass() != KU_PHYSICSVEHICLESTEERINGATTRIBS_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_PHYSICSVEHICLESTEERINGATTRIBS_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x38u);
    }
}
}
