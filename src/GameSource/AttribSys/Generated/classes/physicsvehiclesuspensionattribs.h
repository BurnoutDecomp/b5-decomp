#pragma once

// Attrib::Gen::physicsvehiclesuspensionattribs — generated AttribSys class (vehicle
// suspension attributes schema). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::physicsvehiclesuspensionattribs::physicsvehiclesuspensionattribs @ 0x825BDED0
//
// The X360 build inlines the generated accessor / `using Instance::…` API away, so the
// constructor is the only physicsvehiclesuspensionattribs function in the ledger — this is
// therefore a minimal, X360-faithful recon (class identity + ctor), same generated-ctor
// pattern as physicsvehiclebaseattribs/debrisparams/surfacelist. Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "BrnCommonTypes.h"   // Vector3 (the layout block's RwVector3 members)

namespace Attrib
{
namespace Gen
{
    class physicsvehiclesuspensionattribs : private Instance
    {
    public:
        explicit physicsvehiclesuspensionattribs(Collection* lpCollection = 0, void* lpOwner = 0);

        // DWARF physicsvehiclesuspensionattribs.h:75..:159 (the generated accessors, one `const T& Name() const` per attribute) over the
        // class layout block: the RwVector3 members first, then the 4-byte members, each group in reverse-alphabetical
        // order as the schema lays them out (0x34 bytes, the DefaultDataArea size). Offsets checked against
        // the loads of ARTIST VehicleAttribs::SetupAttribs 0x825F4CD8.
        struct _LayoutStruct
        {
            f32      UpwardMovement;                  // +0x00
            f32      TimeToDampAfterLanding;          // +0x04
            f32      Strength;                        // +0x08
            f32      SpringLength;                    // +0x0C
            f32      RearHeight;                      // +0x10
            f32      MaxYawDampingOnLanding;          // +0x14
            f32      MaxVertVelocityDampingOnLanding; // +0x18
            f32      MaxRollDampingOnLanding;         // +0x1C
            f32      MaxPitchDampingOnLanding;        // +0x20
            f32      InAirDamping;                    // +0x24
            f32      FrontHeight;                     // +0x28
            f32      DownwardMovement;                // +0x2C
            f32      Dampening;                       // +0x30
        };

        const f32&     Dampening() const                       { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Dampening; }   // h:75
        const f32&     DownwardMovement() const                { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DownwardMovement; }   // h:82
        const f32&     FrontHeight() const                     { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FrontHeight; }   // h:89
        const f32&     InAirDamping() const                    { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->InAirDamping; }   // h:96
        const f32&     MaxPitchDampingOnLanding() const        { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MaxPitchDampingOnLanding; }   // h:103
        const f32&     MaxRollDampingOnLanding() const         { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MaxRollDampingOnLanding; }   // h:110
        const f32&     MaxVertVelocityDampingOnLanding() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MaxVertVelocityDampingOnLanding; }   // h:117
        const f32&     MaxYawDampingOnLanding() const          { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MaxYawDampingOnLanding; }   // h:124
        const f32&     RearHeight() const                      { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RearHeight; }   // h:131
        const f32&     SpringLength() const                    { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SpringLength; }   // h:138
        const f32&     Strength() const                        { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Strength; }   // h:145
        const f32&     TimeToDampAfterLanding() const          { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->TimeToDampAfterLanding; }   // h:152
        const f32&     UpwardMovement() const                  { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->UpwardMovement; }   // h:159

        // Re-exposed from the private Instance base (attribs-setup wave, 2026-08-09): the X360
        // consumer (SimpleVehicleAttribs::SetupAttribs @0x825E6778) reads the record through
        // `lwz +4` == mpAttributeData, which is what GetLayoutPointer returns.
        using Instance::GetLayoutPointer;

    };

    CGS_STATIC_ASSERT((sizeof(physicsvehiclesuspensionattribs::_LayoutStruct) == 0x34),
                      "physicsvehiclesuspensionattribs serialised layout must remain 0x34 bytes");

    // Chain the Instance ctor, assert the collection's class is
    // ClassName::physicsvehiclesuspensionattribs, then give the instance a default data
    // area (0x34 bytes) if construction left it without one.
    inline physicsvehiclesuspensionattribs::physicsvehiclesuspensionattribs(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_PHYSICSVEHICLESUSPENSIONATTRIBS_CLASS = 0x4297B5841F5231CFULL; // ARTIST 0x825BDEFC
        if (GetClass() != KU_PHYSICSVEHICLESUSPENSIONATTRIBS_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_PHYSICSVEHICLESUSPENSIONATTRIBS_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x34u);
    }
}
}
