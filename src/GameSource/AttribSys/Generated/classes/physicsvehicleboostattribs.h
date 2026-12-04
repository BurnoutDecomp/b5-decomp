#pragma once

// Attrib::Gen::physicsvehicleboostattribs — generated AttribSys class (per-vehicle
// boost tuning attributes). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::physicsvehicleboostattribs::physicsvehicleboostattribs @ 0x825BDC30
//
// The X360 build inlines the generated accessor / `using Instance::…` API away, so the
// constructor is the only physicsvehicleboostattribs function in the ledger — this is a
// minimal, X360-faithful recon (class identity + ctor), same generated-ctor pattern as
// the sibling classes debrisparams / physicsvehiclebaseattribs / surfacelist. Derives
// from Attrib::Instance. Called by BrnPhysics::Vehicle::VehicleAttribs::SetupAttribs and
// BrnAI::AICar::SetDriver.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "BrnCommonTypes.h"   // Vector3 (the layout block's RwVector3 members)

namespace Attrib
{
namespace Gen
{
    class physicsvehicleboostattribs : private Instance
    {
    public:
        explicit physicsvehicleboostattribs(Collection* lpCollection = 0, void* lpOwner = 0);

        // DWARF physicsvehicleboostattribs.h:75..:180 (the generated accessors, one `const T& Name() const` per attribute) over the
        // class layout block: the RwVector3 members first, then the 4-byte members, each group in reverse-alphabetical
        // order as the schema lays them out (0x40 bytes, the DefaultDataArea size). Offsets checked against
        // the loads of ARTIST VehicleAttribs::SetupAttribs 0x825F4CD8.
        struct _LayoutStruct
        {
            f32      MaxBoostSpeed;          // +0x00
            s32      BoostRule;              // +0x04
            f32      BoostKickTime;          // +0x08
            f32      BoostKickMinTime;       // +0x0C
            f32      BoostKickMaxTime;       // +0x10
            f32      BoostKickMaxStartSpeed; // +0x14
            f32      BoostKickHeightOffset;  // +0x18
            f32      BoostKickAcceleration;  // +0x1C
            f32      BoostKick;              // +0x20
            f32      BoostHeightOffset;      // +0x24
            f32      BoostBase;              // +0x28
            f32      BoostAcceleration;      // +0x2C
            f32      BlueMaxBoostSpeed;      // +0x30
            f32      BlueBoostKickTime;      // +0x34
            f32      BlueBoostKick;          // +0x38
            f32      BlueBoostBase;          // +0x3C
        };

        const f32&     BlueBoostBase() const          { return Layout().BlueBoostBase; }   // h:75
        const f32&     BlueBoostKick() const          { return Layout().BlueBoostKick; }   // h:82
        const f32&     BlueBoostKickTime() const      { return Layout().BlueBoostKickTime; }   // h:89
        const f32&     BlueMaxBoostSpeed() const      { return Layout().BlueMaxBoostSpeed; }   // h:96
        const f32&     BoostAcceleration() const      { return Layout().BoostAcceleration; }   // h:103
        const f32&     BoostBase() const              { return Layout().BoostBase; }   // h:110
        const f32&     BoostHeightOffset() const      { return Layout().BoostHeightOffset; }   // h:117
        const f32&     BoostKick() const              { return Layout().BoostKick; }   // h:124
        const f32&     BoostKickAcceleration() const  { return Layout().BoostKickAcceleration; }   // h:131
        const f32&     BoostKickHeightOffset() const  { return Layout().BoostKickHeightOffset; }   // h:138
        const f32&     BoostKickMaxStartSpeed() const { return Layout().BoostKickMaxStartSpeed; }   // h:145
        const f32&     BoostKickMaxTime() const       { return Layout().BoostKickMaxTime; }   // h:152
        const f32&     BoostKickMinTime() const       { return Layout().BoostKickMinTime; }   // h:159
        const f32&     BoostKickTime() const          { return Layout().BoostKickTime; }   // h:166
        const s32&     BoostRule() const              { return Layout().BoostRule; }   // h:173
        const f32&     MaxBoostSpeed() const          { return Layout().MaxBoostSpeed; }   // h:180

        // Re-exposed from the private Instance base (attribs-data wave, 2026-08-09): the X360
        // consumer (VehicleAttribs::SetupAttribs @0x825F4CD8) reads the record through
        // `lwz +4` == mpAttributeData, which is what GetLayoutPointer returns.
        using Instance::GetLayoutPointer;

    private:
        const _LayoutStruct& Layout() const
        {
            return *static_cast<const _LayoutStruct*>(GetLayoutPointer());
        }
    };

    CGS_STATIC_ASSERT((sizeof(physicsvehicleboostattribs::_LayoutStruct) == 0x40),
                      "physicsvehicleboostattribs serialised layout must remain 0x40 bytes");

    // Chain the Instance ctor, assert the collection's class is
    // ClassName::physicsvehicleboostattribs (skipping the assert when the class is
    // unset/0), then give the instance a default data area (0x40 bytes) if it has none.
    inline physicsvehicleboostattribs::physicsvehicleboostattribs(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_PHYSICSVEHICLEBOOSTATTRIBS_CLASS = 0xEADE7049AF7AB31EULL; // ARTIST 0x825BDC5C
        if (GetClass() != KU_PHYSICSVEHICLEBOOSTATTRIBS_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_PHYSICSVEHICLEBOOSTATTRIBS_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x40u);
    }
}
}
