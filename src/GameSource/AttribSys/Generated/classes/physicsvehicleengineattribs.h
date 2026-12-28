#pragma once

// Attrib::Gen::physicsvehicleengineattribs — generated AttribSys class (physics vehicle
// engine tuning attributes). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::physicsvehicleengineattribs::physicsvehicleengineattribs @ 0x825BDD80
//
// The X360 build inlines the generated accessor / `using Instance::…` API away, so the
// constructor is the only physicsvehicleengineattribs function in the ledger — this is
// therefore a minimal, X360-faithful recon (class identity + ctor), same generated-ctor
// pattern as physicsvehiclebaseattribs/debrisparams/surfacelist. Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "BrnCommonTypes.h"   // Vector3 (the layout block's six RwVector3 rows)

#include <cstring>

namespace Attrib
{
namespace Gen
{
    class physicsvehicleengineattribs : private Instance
    {
    public:
        // DWARF physicsvehicleengineattribs.h:73..:170 (the generated accessors, one `const T& Name() const`
        // per attribute) over the class layout block: the six RwVector3 rows first, then the twelve Floats,
        // reverse-alphabetically as the schema lays them out (0x90 bytes, the DefaultDataArea size below).
        // The DWARF spells the member types `physicsvehiclebaseattribs::_LayoutStruct::RwVector3` / `::Float`
        // (typedefs of Vector3 and float). Offsets: ARTIST EngineAttribs::InitializeFromAttribs 0x825CF278
        // (lvx128 at +0x40 / +0x50, lvlx at +0x60..+0x8C, lfs +0x84).
        struct _LayoutStruct
        {
            Vector3 TorqueScales2;              // +0x00
            Vector3 TorqueScales1;              // +0x10
            Vector3 GearUpRPMs2;                // +0x20
            Vector3 GearUpRPMs1;                // +0x30
            Vector3 GearRatios2;                // +0x40
            Vector3 GearRatios1;                // +0x50
            f32     TransmissionEfficiency;     // +0x60
            f32     TorqueFallOffRPM;           // +0x64
            f32     MaxTorque;                  // +0x68
            f32     MaxRPM;                     // +0x6C
            f32     LSDMGearUpSpeed;            // +0x70
            f32     GearChangeTime;             // +0x74
            f32     FlyWheelInertia;            // +0x78
            f32     FlyWheelFriction;           // +0x7C
            f32     EngineResistance;           // +0x80
            f32     EngineLowEndTorqueFactor;   // +0x84
            f32     EngineBraking;              // +0x88
            f32     Differential;               // +0x8C
        };

        explicit physicsvehicleengineattribs(Collection* lpCollection = 0, void* lpOwner = 0);

        const f32&     Differential() const               { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Differential; }                // h:75
        const f32&     EngineBraking() const              { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->EngineBraking; }               // h:82
        const f32&     EngineLowEndTorqueFactor() const   { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->EngineLowEndTorqueFactor; }    // h:89
        const f32&     EngineResistance() const           { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->EngineResistance; }            // h:96
        const f32&     FlyWheelFriction() const           { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FlyWheelFriction; }            // h:103
        const f32&     FlyWheelInertia() const            { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FlyWheelInertia; }             // h:110
        const f32&     GearChangeTime() const             { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GearChangeTime; }              // h:117
        const Vector3& GearRatios1() const                { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GearRatios1; }                 // h:124
        const Vector3& GearRatios2() const                { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GearRatios2; }
        const Vector3& GearUpRPMs1() const                { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GearUpRPMs1; }
        const Vector3& GearUpRPMs2() const                { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GearUpRPMs2; }
        const f32&     LSDMGearUpSpeed() const            { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LSDMGearUpSpeed; }
        const f32&     MaxRPM() const                     { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MaxRPM; }
        const f32&     MaxTorque() const                  { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MaxTorque; }
        const f32&     TorqueFallOffRPM() const           { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->TorqueFallOffRPM; }
        const Vector3& TorqueScales1() const              { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->TorqueScales1; }
        const Vector3& TorqueScales2() const              { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->TorqueScales2; }
        const f32&     TransmissionEfficiency() const     { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->TransmissionEfficiency; }

        // Re-exposed from the private Instance base (attribs-data wave, 2026-08-09): the X360
        // consumer (VehicleAttribs::SetupAttribs @0x825F4CD8) reads the record through
        // `lwz +4` == mpAttributeData, which is what GetLayoutPointer returns.
        using Instance::GetLayoutPointer;

        // The two authored GearUpRPM vec3s occupy +0x20/+0x30 in the generated
        // layout (three gears apiece). VehicleState::UpdateParams reduces these
        // six values to the audio graph's maximum RPM, exactly as ARTIST does.
        f32 GetGearUpRPM(u32 auGear) const
        {
            if (auGear >= 6 || !GetLayoutPointer())
                return 0.0f;
            const u32 luGroup = auGear / 3;
            const u32 luLane = auGear % 3;
            f32 lfValue = 0.0f;
            const u8* lpData = static_cast<const u8*>(GetLayoutPointer());
            std::memcpy(&lfValue, lpData + 0x20 + luGroup * 0x10 + luLane * 4,
                        sizeof(lfValue));
            return lfValue;
        }

    };

    CGS_STATIC_ASSERT((sizeof(physicsvehicleengineattribs::_LayoutStruct) == 0x90),
                      "physicsvehicleengineattribs serialised layout must remain 0x90 bytes");

    // Chain the Instance ctor, assert the collection's class is
    // ClassName::physicsvehicleengineattribs, then give the instance a default data area
    // (0x90 bytes) if construction left it without one.
    inline physicsvehicleengineattribs::physicsvehicleengineattribs(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_PHYSICSVEHICLEENGINEATTRIBS_CLASS = 0xF850281CA54C9B92ULL; // ARTIST 0x825BDDAC
        if (GetClass() != KU_PHYSICSVEHICLEENGINEATTRIBS_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_PHYSICSVEHICLEENGINEATTRIBS_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x90u);
    }
}
}
