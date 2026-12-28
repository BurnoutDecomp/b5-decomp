#pragma once

// Attrib::Gen::proceduralshake -- generated AttribSys class (procedural camera-shake
// attributes: Pitch/Roll/Yaw Frequency+Scale + ShakeMethod). Reconstructed from
// BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::proceduralshake::proceduralshake @ 0x8220AE30
//
// The X360 build inlines the generated accessor / `using Instance::...` API away, so the
// constructor is the only proceduralshake function in the ledger (minimal, X360-faithful
// recon), same shape as the sibling generated classes debrisparams / iceanim /
// surfacelist. Derives from Attrib::Instance. Consumed by
// BrnDirector::KeyAnimShakeController::Update.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"

namespace Attrib
{
namespace Gen
{
    class proceduralshake : private Instance
    {
    public:
        // The FULL 64-bit class key. RECOVERED 2026-09-06 (camera-shake lane) from the ctor
        // @0x8220AE30: `lis 0xB8FD / ori 0xFFFF / lis 0x88C5 / ori 0xA4BD / insrdi r11,r10,32,0`
        // -> 0x88C5A4BD_B8FDFFFF. Its ONE consumer, KeyAnimShakeController::Update
        // @0x8223D488, compares a shot-list RefSpec against exactly this doubleword before it
        // constructs one, so the low word alone is not enough there.
        static const u64 KU_PROCEDURALSHAKE_CLASS_KEY = 0x88C5A4BDB8FDFFFFull;

        explicit proceduralshake(Collection* lpCollection = 0, void* lpOwner = 0);

        // ⭐ THE REFSPEC ctor -- and it is the one the console symbol actually IS.
        // ADDITIVE 2026-09-06 (camera-shake lane). `Attrib::Gen::proceduralshake::
        // proceduralshake` @0x8220AE30 opens with `bl sub_8280A248`, i.e.
        // Attrib::Instance::Instance(const RefSpec&, void*) -- NOT the Collection* ctor this
        // header modelled as the whole class. Its only xref is
        // BrnDirector::KeyAnimShakeController::Update, which builds one over a shake-anim
        // shot-list element. Same body shape as the Collection* sibling below (class check,
        // then a 0x1C-byte default data area when the resolve produced no layout block) and
        // the same shape as iceanim's committed RefSpec ctor.
        proceduralshake(const RefSpec& lrRefSpec, void* lpOwner);

        // Re-exported past the PRIVATE inheritance, exactly as cameradefaults and
        // cameraexternalbehaviour already do it: the console reads this record's attribute
        // data (`lwz r11, 4(instance)` then +0x00/+0x04/+0x08/+0x0C/+0x10/+0x14/+0x18) and
        // that slot is +0x04 on console and +0x08 here, so the ONLY sound way to reach it is
        // the accessor.
        using Instance::GetLayoutPointer;

        static u64 ClassKey() { return KU_PROCEDURALSHAKE_CLASS_KEY; }

        // DWARF proceduralshake.h: the accessors read the class layout block, a _LayoutStruct with one member per attribute (largest first, then in
        // reverse-alphabetical order).
        struct _LayoutStruct
        {
            f32          YawScale;                        // +0x00
            f32          YawFrequency;                    // +0x04
            s32          ShakeMethod;                     // +0x08
            f32          RollScale;                       // +0x0C
            f32          RollFrequency;                   // +0x10
            f32          PitchScale;                      // +0x14
            f32          PitchFrequency;                  // +0x18
        };

        // DWARF proceduralshake.h:153..:159 names the seven attributes; the layout offsets are those of
        // KeyAnimShakeController::Update's reads (0x8223D960..0x8223D984).
        const f32& YawScale() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->YawScale; }
        const f32& YawFrequency() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->YawFrequency; }
        const s32& ShakeMethod() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->ShakeMethod; }
        const f32& RollScale() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RollScale; }
        const f32& RollFrequency() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RollFrequency; }
        const f32& PitchScale() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->PitchScale; }
        const f32& PitchFrequency() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->PitchFrequency; }
    };

    // Chain the Instance ctor, assert the collection's class is ClassName::proceduralshake
    // (skipping the assert when the class matches or is unset/0), then give the instance a
    // default data area (0x1C bytes) if it has none.
    inline proceduralshake::proceduralshake(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {

        if (GetClass() != KU_PROCEDURALSHAKE_CLASS_KEY && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_PROCEDURALSHAKE_CLASS_KEY, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x1Cu);
    }

    // X360 @0x8220AE30, statement for statement:
    //     bl sub_8280A248                       ; Instance(refspec, owner)
    //     GetClass() == 0x88C5A4BD_B8FDFFFF ?   -> skip
    //     GetClass() == 0                   ?   -> skip
    //     AssertOnClassCheck(GetClass(), ClassKey(), GetCollection())
    //     if (!mpAttributeData) mpAttributeData = DefaultDataArea(0x1C)
    inline proceduralshake::proceduralshake(const RefSpec& lrRefSpec, void* lpOwner)
        : Instance(lrRefSpec, lpOwner)
    {

        if (GetClass() != KU_PROCEDURALSHAKE_CLASS_KEY && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_PROCEDURALSHAKE_CLASS_KEY, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x1Cu);
    }
}
}
