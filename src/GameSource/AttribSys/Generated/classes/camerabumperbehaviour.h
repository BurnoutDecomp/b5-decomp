#pragma once

// Attrib::Gen::camerabumperbehaviour — generated AttribSys class (bumper-camera
// behaviour parameters). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::camerabumperbehaviour::camerabumperbehaviour @ 0x82206550
//
// class-sourced (no LegacySrc partial source / DWARF for this TU) — same generated-ctor
// pattern as debrisparams / surfacelist / iceanim. The X360 build inlines the generated
// accessor / `using` API away, so the constructor is the only camerabumperbehaviour
// function in the ledger (minimal X360-faithful recon). Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"

namespace Attrib
{
namespace Gen
{
    class camerabumperbehaviour : private Instance
    {
    public:
        // DWARF camerabumperbehaviour.h:18: the collection parameter is `const Attrib::Collection*` (ARTIST passes the result of
        // RefSpec::GetCollection straight in). This tree's Instance base takes a mutable Collection*, so the
        // constructor drops the qualifier once here rather than at every call site.
        explicit camerabumperbehaviour(const Collection* lpCollection = 0, void* lpOwner = 0);

        // ADDED 2026-08-02 (camera parameter-chain wave) -- see the identical note on the
        // sibling cameraexternalbehaviour.h. The console reads `lwz r11,0(inst)` (IsValid)
        // and `lwz r11,4(inst)` then `lfs f0,0x18(r11)` (the data area, whose +0x18 is the
        // BUMPER cam's mfBoostFOV) at every use site. Instance is a private base here.
        using Instance::IsValid;
        using Instance::GetLayoutPointer;

        // DWARF camerabumperbehaviour.h:73..:316: the generated scalar accessors, `const T& Name() const`. Each reads the layout
        // field with no null test: ARTIST re-loads `lwz r11,4(inst)` before every field (BehaviourGameplayBumper::
        // Parameters::Set 0x821F9550..). The offsets follow the DWARF accessors in name order, high address
        // first (the same order as the Set bodies' loads).
        const f32& AccelerationDampening() const { return FloatAt(0x28u); }
        const f32& AccelerationResponse() const { return FloatAt(0x24u); }
        const f32& BodyPitchScale() const { return FloatAt(0x20u); }
        const f32& BodyRollScale() const { return FloatAt(0x1Cu); }
        const f32& BoostFieldOfView() const { return FloatAt(0x18u); }
        const f32& FieldOfView() const { return FloatAt(0x14u); }
        const f32& PitchSpring() const { return FloatAt(0x10u); }
        const f32& RollSpring() const { return FloatAt(0x0Cu); }
        const f32& YawSpring() const { return FloatAt(0x08u); }
        const f32& YOffset() const { return FloatAt(0x04u); }
        const f32& ZOffset() const { return FloatAt(0x00u); }

    private:
        const f32& FloatAt(u32 luOffset) const
        {
            // Cast evidence: the layout area is untyped attribute data; ARTIST 0x821F954C..0x821F95CC reads each field as an
            // f32 at a fixed offset from the instance's layout pointer (`lwz r11,4(r4)` then `lfs f0, <off>(r11)`).
            return *reinterpret_cast<const f32*>(static_cast<const u8*>(GetLayoutPointer()) + luOffset);
        }
    };

    // Chain the Instance ctor, assert the collection's class is
    // ClassName::camerabumperbehaviour (skipping the assert when the class is unset/0),
    // then give the instance a default data area (0x2C bytes) if it has none.
    inline camerabumperbehaviour::camerabumperbehaviour(const Collection* lpCollection, void* lpOwner)
        // Cast evidence: DWARF camerabumperbehaviour.h:18 takes `const Attrib::Collection*`; this tree's Instance base
        // (AttribSys 1.2.1.2 attribinstance.h:263) takes a mutable `Collection*`.
        : Instance(const_cast<Collection*>(lpCollection), lpOwner)
    {
        static const u64 KU_CAMERABUMPERBEHAVIOUR_CLASS = 0xF3E3F8EF855F4F99ULL; // ARTIST 0x8220657C
        if (GetClass() != KU_CAMERABUMPERBEHAVIOUR_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_CAMERABUMPERBEHAVIOUR_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x2Cu);
    }
}
}
