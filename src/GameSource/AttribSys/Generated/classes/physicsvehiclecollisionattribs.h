#pragma once

// Attrib::Gen::physicsvehiclecollisionattribs — generated AttribSys class (physics
// vehicle-collision attribute schema). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::physicsvehiclecollisionattribs::physicsvehiclecollisionattribs @ 0x825BDCD8
//
// class-sourced (no LegacySrc partial source / DWARF for this TU) — same generated-ctor
// pattern as the sibling generated classes physicsvehiclebaseattribs / surfacelist /
// debrisparams / iceanim. The X360 build inlines the generated accessor / `using` API
// away, so the constructor is the only physicsvehiclecollisionattribs function in the
// ledger (minimal X360-faithful recon). Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "BrnCommonTypes.h"   // Vector3 (the layout block's RwVector3 members)

namespace Attrib
{
namespace Gen
{
    class physicsvehiclecollisionattribs : private Instance
    {
    public:
        explicit physicsvehiclecollisionattribs(Collection* lpCollection = 0, void* lpOwner = 0);

        // DWARF physicsvehiclecollisionattribs.h:75..:75 (the generated accessors, one `const T& Name() const` per attribute) over the
        // class layout block: the RwVector3 members first, then the 4-byte members, each group in reverse-alphabetical
        // order as the schema lays them out (0x10 bytes, the DefaultDataArea size). Offsets checked against
        // the loads of ARTIST VehicleAttribs::SetupAttribs 0x825F4CD8.
        struct _LayoutStruct
        {
            Vector3  BodyBox; // +0x00
        };

        const Vector3& BodyBox() const { return Layout().BodyBox; }   // h:75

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

    CGS_STATIC_ASSERT((sizeof(physicsvehiclecollisionattribs::_LayoutStruct) == 0x10),
                      "physicsvehiclecollisionattribs serialised layout must remain 0x10 bytes");

    // Chain the Instance ctor, assert the collection's class is
    // ClassName::physicsvehiclecollisionattribs (skipping the assert when the class is
    // unset/0), then give the instance a default data area (0x10 bytes) if it has none.
    //
    // ARTIST 0x825BDD04 constructs the full class key 0xDF956BC0568F138C.
    inline physicsvehiclecollisionattribs::physicsvehiclecollisionattribs(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_PHYSICSVEHICLECOLLISIONATTRIBS_CLASS = 0xDF956BC0568F138CULL; // ARTIST 0x825BDD04
        if (GetClass() != KU_PHYSICSVEHICLECOLLISIONATTRIBS_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_PHYSICSVEHICLECOLLISIONATTRIBS_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x10u);
    }
}
}
