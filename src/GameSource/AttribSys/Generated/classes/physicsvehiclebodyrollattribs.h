#pragma once

// Attrib::Gen::physicsvehiclebodyrollattribs — generated AttribSys class (vehicle body-roll physics attributes).
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::physicsvehiclebodyrollattribs::physicsvehiclebodyrollattribs @ 0x825BDF78
//
// class-sourced (no DWARF for this TU) — same generated-ctor pattern as debrisparams /
// physicsvehiclebaseattribs / surfacelist. The X360 build inlines the generated accessor / `using
// Instance::…` API away, so the constructor is the only physicsvehiclebodyrollattribs function in
// the ledger (minimal X360-faithful recon). Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "BrnCommonTypes.h"   // Vector3 (the layout block's RwVector3 members)

namespace Attrib
{
namespace Gen
{
    class physicsvehiclebodyrollattribs : private Instance
    {
    public:
        explicit physicsvehiclebodyrollattribs(Collection* lpCollection = 0, void* lpOwner = 0);

        // DWARF physicsvehiclebodyrollattribs.h:75..:138 (the generated accessors, one `const T& Name() const` per attribute) over the
        // class layout block: the RwVector3 members first, then the 4-byte members, each group in reverse-alphabetical
        // order as the schema lays them out (0x28 bytes, the DefaultDataArea size). Offsets checked against
        // the loads of ARTIST VehicleAttribs::SetupAttribs 0x825F4CD8.
        struct _LayoutStruct
        {
            f32      WheelLongForceHeightOffset; // +0x00
            f32      WheelLatForceHeightOffset;  // +0x04
            f32      WeightTransferDecayZ;       // +0x08
            f32      WeightTransferDecayX;       // +0x0C
            f32      RollSpringStiffness;        // +0x10
            f32      RollSpringDampening;        // +0x14
            f32      PitchSpringStiffness;       // +0x18
            f32      PitchSpringDampening;       // +0x1C
            f32      FactorOfWeightZ;            // +0x20
            f32      FactorOfWeightX;            // +0x24
        };

        const f32&     FactorOfWeightX() const            { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FactorOfWeightX; }   // h:75
        const f32&     FactorOfWeightZ() const            { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FactorOfWeightZ; }   // h:82
        const f32&     PitchSpringDampening() const       { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->PitchSpringDampening; }   // h:89
        const f32&     PitchSpringStiffness() const       { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->PitchSpringStiffness; }   // h:96
        const f32&     RollSpringDampening() const        { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RollSpringDampening; }   // h:103
        const f32&     RollSpringStiffness() const        { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RollSpringStiffness; }   // h:110
        const f32&     WeightTransferDecayX() const       { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->WeightTransferDecayX; }   // h:117
        const f32&     WeightTransferDecayZ() const       { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->WeightTransferDecayZ; }   // h:124
        const f32&     WheelLatForceHeightOffset() const  { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->WheelLatForceHeightOffset; }   // h:131
        const f32&     WheelLongForceHeightOffset() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->WheelLongForceHeightOffset; }   // h:138

        // Re-exposed from the private Instance base (attribs-data wave, 2026-08-09): the X360
        // consumer (VehicleAttribs::SetupAttribs @0x825F4CD8) reads the record through
        // `lwz +4` == mpAttributeData, which is what GetLayoutPointer returns.
        using Instance::GetLayoutPointer;

    };

    CGS_STATIC_ASSERT((sizeof(physicsvehiclebodyrollattribs::_LayoutStruct) == 0x28),
                      "physicsvehiclebodyrollattribs serialised layout must remain 0x28 bytes");

    // Chain the Instance ctor, assert the collection's class is
    // ClassName::physicsvehiclebodyrollattribs, then give the instance a default data area
    // (0x28 bytes) if construction left it without one.
    inline physicsvehiclebodyrollattribs::physicsvehiclebodyrollattribs(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_PHYSICSVEHICLEBODYROLLATTRIBS_CLASS = 0x2E3B1DC7D248445EULL; // ARTIST 0x825BDFA4
        if (GetClass() != KU_PHYSICSVEHICLEBODYROLLATTRIBS_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_PHYSICSVEHICLEBODYROLLATTRIBS_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x28u);
    }
}
}
