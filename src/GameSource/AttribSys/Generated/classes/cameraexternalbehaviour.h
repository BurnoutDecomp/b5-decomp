#pragma once

// Attrib::Gen::cameraexternalbehaviour — generated AttribSys class (external camera
// behaviour parameters). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::cameraexternalbehaviour::cameraexternalbehaviour @ 0x822064A8
//
// class-sourced (no LegacySrc partial source / DWARF for this TU) — same generated-ctor
// pattern as debrisparams/surfacelist. The X360 build inlines the generated accessor /
// `using Instance::…` API away, so the constructor is the only cameraexternalbehaviour
// function in the ledger (minimal X360-faithful recon). Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"

namespace Attrib
{
namespace Gen
{
    class cameraexternalbehaviour : private Instance
    {
    public:
        // DWARF cameraexternalbehaviour.h:18: the collection parameter is `const Attrib::Collection*` (ARTIST passes the result of
        // RefSpec::GetCollection straight in). This tree's Instance base takes a mutable Collection*, so the
        // constructor drops the qualifier once here rather than at every call site.
        explicit cameraexternalbehaviour(const Collection* lpCollection = 0, void* lpOwner = 0);

        // ADDED 2026-08-02 (camera parameter-chain wave). The two base members the console
        // reads straight off the stack instance at every one of this class's four use sites
        // (MainDirector::ProcessNewVehicleEvents @0x8221A6B0 / UpdateAttribSys @0x8221AFD0,
        // BrnDirectorVehicleInputInterface::NewVehicle @0x822CBA90, ReplayDirector::
        // PreSceneQueryUpdate @0x8225BD28):
        //   `lwz r11, 0(inst)` + `cmplwi r11,0`  -- the collection, i.e. IsValid()
        //   `lwz r11, 4(inst)` then `lfs f0, 0x40(r11)` -- the attribute DATA AREA, whose
        //     +0x40 is mfBoostFOV and which BehaviourGameplayExternal::Parameters::Set reads
        //     as its whole f32 source array.
        // Re-exported rather than re-derived because Instance is a PRIVATE base here (same
        // using-declaration precedent as cameradefaults.h:71 / shotgroup.h).
        using Instance::IsValid;
        using Instance::GetLayoutPointer;

        // DWARF cameraexternalbehaviour.h:73..:316: the generated scalar accessors, `const T& Name() const`. Each reads the layout
        // field with no null test: ARTIST re-loads `lwz r11,4(inst)` before every field (BehaviourGameplayExternal::
        // Parameters::Set 0x821F9228..). The offsets follow the DWARF accessors in name order, high address
        // first (the same order as the Set bodies' loads).
        const f32& BoostFieldOfView() const { return FloatAt(0x40u); }
        const f32& BoostFieldOfViewZoom() const { return FloatAt(0x3Cu); }
        const f32& DownAngle() const { return FloatAt(0x38u); }
        const f32& DriftYawSpring() const { return FloatAt(0x34u); }
        const f32& FieldOfView() const { return FloatAt(0x30u); }
        const f32& PitchSpring() const { return FloatAt(0x2Cu); }
        const f32& PivotHeight() const { return FloatAt(0x28u); }
        const f32& PivotLength() const { return FloatAt(0x24u); }
        const f32& PivotZOffset() const { return FloatAt(0x20u); }
        const f32& SlideXScale() const { return FloatAt(0x1Cu); }
        const f32& SlideYScale() const { return FloatAt(0x18u); }
        const f32& SlideZOffsetMax() const { return FloatAt(0x14u); }
        const f32& TiltAroundCar() const { return FloatAt(0x10u); }
        const f32& TiltCameraScale() const { return FloatAt(0x0Cu); }
        const f32& YawSpring() const { return FloatAt(0x08u); }
        const f32& ZAndTiltCutoffSpeedMPH() const { return FloatAt(0x04u); }
        const f32& ZDistanceScale() const { return FloatAt(0x00u); }

    private:
        const f32& FloatAt(u32 luOffset) const
        {
            // Cast evidence: the layout area is untyped attribute data; ARTIST 0x821F9228..0x821F9490 reads each field as an
            // f32 at a fixed offset from the instance's layout pointer (`lwz r11,4(r4)` then `lfs f0, <off>(r11)`).
            return *reinterpret_cast<const f32*>(static_cast<const u8*>(GetLayoutPointer()) + luOffset);
        }
    };

    // Chain the Instance ctor, assert the collection's class is ClassName::cameraexternalbehaviour,
    // then give the instance a default data area (0x44 bytes) if it has none.
    inline cameraexternalbehaviour::cameraexternalbehaviour(const Collection* lpCollection, void* lpOwner)
        // Cast evidence: DWARF cameraexternalbehaviour.h:18 takes `const Attrib::Collection*`; this tree's Instance base
        // (AttribSys 1.2.1.2 attribinstance.h:263) takes a mutable `Collection*`.
        : Instance(const_cast<Collection*>(lpCollection), lpOwner)
    {
        static const u64 KU_CAMERAEXTERNALBEHAVIOUR_CLASS = 0xE9EDA3B8C4EA3C84ULL; // ARTIST 0x822064D4
        if (GetClass() != KU_CAMERAEXTERNALBEHAVIOUR_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_CAMERAEXTERNALBEHAVIOUR_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x44u);
    }
}
}
