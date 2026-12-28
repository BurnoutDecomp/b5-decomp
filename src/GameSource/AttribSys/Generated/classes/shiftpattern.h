#pragma once

// Attrib::Gen::shiftpattern — generated AttribSys class (vehicle shift-pattern
// attributes). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::shiftpattern::shiftpattern @ 0x82696468
//
// class-sourced (no DWARF for this TU) — same generated-ctor pattern as surfacelist/debrisparams.
// The X360 build inlines the generated accessor / `using` API away, so the constructor is the only
// shiftpattern function in the ledger (minimal X360-faithful recon). Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "BrnCommonTypes.h"

#include <cstring>

namespace Attrib
{
namespace Gen
{
    class shiftpattern : private Instance
    {
    public:
        explicit shiftpattern(Collection* lpCollection = 0, void* lpOwner = 0);

        // DWARF shiftpattern.h:280 `void ChangeWithDefault(const Attrib::RefSpec&)`.
        void ChangeWithDefault(const RefSpec& lrRefSpec)
        {
            Instance::ChangeWithDefault(lrRefSpec);
        }

        // DWARF shiftpattern.h: the accessors read the class layout block, a _LayoutStruct with one member per attribute (largest first, then in
        // reverse-alphabetical order).
        struct _LayoutStruct
        {
            Matrix44     UpEngageCurve;                   // +0x00
            Matrix44     UpDisengageFallCurve;            // +0x40
            f32          UpEngageTime;                    // +0x80
            f32          UpEngageRpm;                     // +0x84
            f32          UpEngageAttackTime;              // +0x88
            f32          UpEngageAttackGain;              // +0x8C
            f32          UpDisengageFallTime;             // +0x90
            f32          UpDisengageFallRpm;              // +0x94
            f32          LfoRpmFrequency;                 // +0x98
            f32          LfoRpmDecayTime;                 // +0x9C
            f32          LfoRpmAmplitude6thGear;          // +0xA0
            f32          LfoRpmAmplitude5thGear;          // +0xA4
            f32          LfoRpmAmplitude4thGear;          // +0xA8
            f32          LfoRpmAmplitude3rdGear;          // +0xAC
            f32          LfoRpmAmplitude2ndGear;          // +0xB0
            f32          LfoRpmAmplitude1stGear;          // +0xB4
            f32          LfoGainFrequency;                // +0xB8
            f32          LfoGainDecayTime;                // +0xBC
            f32          LfoGainAmplitude6thGear;         // +0xC0
            f32          LfoGainAmplitude5thGear;         // +0xC4
            f32          LfoGainAmplitude4thGear;         // +0xC8
            f32          LfoGainAmplitude3rdGear;         // +0xCC
            f32          LfoGainAmplitude2ndGear;         // +0xD0
            f32          LfoGainAmplitude1stGear;         // +0xD4
            f32          DownEngageRiseTime;              // +0xD8
            f32          DownEngageRiseRpm;               // +0xDC
            f32          DownEngageFallTime;              // +0xE0
            f32          DownEngageFallRpm;               // +0xE4
            f32          DownDisengageFallTime;           // +0xE8
            f32          DownDisengageFallRpm;            // +0xEC
        };

        // DWARF shiftpattern.h:280.. `const _LayoutStruct::Float& Name() const` / `const Matrix44& Name() const`: each reads the
        // layout data at a fixed offset with no null test and no copy (ARTIST ShiftControl::UpdateRPM 0x826CC5F8..0x826CC688
        // loads the curve rows straight from the data pointer `lwz r30,0x4c(r31)` and UpEngageRpm as `lfs f12,0x84(r30)`).
        // The curve at offset 0 is DWARF's UpEngageCurve: the unit's accessor list names UpEngageCurve before UpEngageRpm in
        // UpdateRPM / UpdateGearShiftState and never UpDisengageFallCurve (the second matrix).
        const Matrix44& UpEngageCurve() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->UpEngageCurve; }
        const f32& UpEngageTime() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->UpEngageTime; }
        const f32& UpEngageRpm() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->UpEngageRpm; }
        const f32& UpEngageAttackTime() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->UpEngageAttackTime; }
        const f32& UpEngageAttackGain() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->UpEngageAttackGain; }
        const f32& UpDisengageFallTime() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->UpDisengageFallTime; }
        const f32& UpDisengageFallRpm() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->UpDisengageFallRpm; }
        // DWARF shiftpattern.h names the LFO fields LfoRpm* / LfoGain*; ShiftControl::PostShiftFX_Init (ARTIST 0x82699610)
        // reads the first six rpm amplitudes (0xB4 .. 0xA0 in gear order, 0x8269961C / 0x82699630 / 0x8269963C /
        // 0x8269964C / 0x8269965C / 0x8269966C) and the first two gain amplitudes (0xD4, 0xD0): the unit's accessor list
        // names LfoGainAmplitude3rdGear..6thGear nowhere, so they are not declared here.
        const f32& LfoRpmFrequency() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LfoRpmFrequency; }
        const f32& LfoRpmDecayTime() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LfoRpmDecayTime; }
        const f32& LfoRpmAmplitude6thGear() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LfoRpmAmplitude6thGear; }
        const f32& LfoRpmAmplitude5thGear() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LfoRpmAmplitude5thGear; }
        const f32& LfoRpmAmplitude4thGear() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LfoRpmAmplitude4thGear; }
        const f32& LfoRpmAmplitude3rdGear() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LfoRpmAmplitude3rdGear; }
        const f32& LfoRpmAmplitude2ndGear() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LfoRpmAmplitude2ndGear; }
        const f32& LfoRpmAmplitude1stGear() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LfoRpmAmplitude1stGear; }
        const f32& LfoGainFrequency() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LfoGainFrequency; }
        const f32& LfoGainDecayTime() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LfoGainDecayTime; }
        const f32& LfoGainAmplitude2ndGear() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LfoGainAmplitude2ndGear; }
        const f32& LfoGainAmplitude1stGear() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LfoGainAmplitude1stGear; }
        const f32& DownEngageRiseTime() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DownEngageRiseTime; }
        const f32& DownEngageRiseRpm() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DownEngageRiseRpm; }
        const f32& DownEngageFallTime() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DownEngageFallTime; }
        const f32& DownEngageFallRpm() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DownEngageFallRpm; }
        const f32& DownDisengageFallTime() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DownDisengageFallTime; }
        const f32& DownDisengageFallRpm() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DownDisengageFallRpm; }


    };

    // Chain the Instance ctor, assert the collection's class is ClassName::shiftpattern,
    // then give the instance a default data area (0xF0 bytes) if it has none.
    inline shiftpattern::shiftpattern(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_SHIFTPATTERN_CLASS = 0xEB964A6E6C79E433ULL; // ARTIST 0x82696494
        if (GetClass() != KU_SHIFTPATTERN_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_SHIFTPATTERN_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0xF0u);
    }
}
}
