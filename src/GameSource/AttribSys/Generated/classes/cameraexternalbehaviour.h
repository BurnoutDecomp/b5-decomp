#pragma once

// Attrib::Gen::cameraexternalbehaviour — generated AttribSys class (external camera
// behaviour parameters). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::cameraexternalbehaviour::cameraexternalbehaviour @ 0x822064A8
//
// class-sourced (no DWARF for this TU) — same generated-ctor pattern as debrisparams/surfacelist.
// The X360 build inlines the generated accessor / `using Instance::…` API away, so the constructor
// is the only cameraexternalbehaviour function in the ledger (minimal X360-faithful recon). Derives
// from Attrib::Instance.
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

        // DWARF cameraexternalbehaviour.h: the accessors read the class layout block, a _LayoutStruct with one member per attribute (largest first, then in
        // reverse-alphabetical order).
        struct _LayoutStruct
        {
            f32          ZDistanceScale;                  // +0x00
            f32          ZAndTiltCutoffSpeedMPH;          // +0x04
            f32          YawSpring;                       // +0x08
            f32          TiltCameraScale;                 // +0x0C
            f32          TiltAroundCar;                   // +0x10
            f32          SlideZOffsetMax;                 // +0x14
            f32          SlideYScale;                     // +0x18
            f32          SlideXScale;                     // +0x1C
            f32          PivotZOffset;                    // +0x20
            f32          PivotLength;                     // +0x24
            f32          PivotHeight;                     // +0x28
            f32          PitchSpring;                     // +0x2C
            f32          FieldOfView;                     // +0x30
            f32          DriftYawSpring;                  // +0x34
            f32          DownAngle;                       // +0x38
            f32          BoostFieldOfViewZoom;            // +0x3C
            f32          BoostFieldOfView;                // +0x40
        };

        // DWARF cameraexternalbehaviour.h:73..:316: the generated scalar accessors, `const T& Name() const`. Each reads the layout
        // field with no null test: ARTIST re-loads `lwz r11,4(inst)` before every field (BehaviourGameplayExternal::
        // Parameters::Set 0x821F9228..). The offsets follow the DWARF accessors in name order, high address
        // first (the same order as the Set bodies' loads).
        const f32& BoostFieldOfView() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->BoostFieldOfView; }
        const f32& BoostFieldOfViewZoom() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->BoostFieldOfViewZoom; }
        const f32& DownAngle() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DownAngle; }
        const f32& DriftYawSpring() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DriftYawSpring; }
        const f32& FieldOfView() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FieldOfView; }
        const f32& PitchSpring() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->PitchSpring; }
        const f32& PivotHeight() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->PivotHeight; }
        const f32& PivotLength() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->PivotLength; }
        const f32& PivotZOffset() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->PivotZOffset; }
        const f32& SlideXScale() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SlideXScale; }
        const f32& SlideYScale() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SlideYScale; }
        const f32& SlideZOffsetMax() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SlideZOffsetMax; }
        const f32& TiltAroundCar() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->TiltAroundCar; }
        const f32& TiltCameraScale() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->TiltCameraScale; }
        const f32& YawSpring() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->YawSpring; }
        const f32& ZAndTiltCutoffSpeedMPH() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->ZAndTiltCutoffSpeedMPH; }
        const f32& ZDistanceScale() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->ZDistanceScale; }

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
