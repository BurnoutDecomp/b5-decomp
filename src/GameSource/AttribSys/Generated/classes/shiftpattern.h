#pragma once

// Attrib::Gen::shiftpattern — generated AttribSys class (vehicle shift-pattern
// attributes). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::shiftpattern::shiftpattern @ 0x82696468
//
// class-sourced (no LegacySrc partial source / DWARF for this TU) — same generated-ctor
// pattern as surfacelist/debrisparams. The X360 build inlines the generated accessor /
// `using` API away, so the constructor is the only shiftpattern function in the ledger
// (minimal X360-faithful recon). Derives from Attrib::Instance.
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

        // DWARF shiftpattern.h:280.. `const _LayoutStruct::Float& Name() const` / `const Matrix44& Name() const`: each reads the
        // layout data at a fixed offset with no null test and no copy (ARTIST ShiftControl::UpdateRPM 0x826CC5F8..0x826CC688
        // loads the curve rows straight from the data pointer `lwz r30,0x4c(r31)` and UpEngageRpm as `lfs f12,0x84(r30)`).
        const Matrix44& UpDisengageFallCurve() const { return MatrixAt(0x00u); }
        const f32& UpEngageTime() const { return FloatAt(0x80u); }
        const f32& UpEngageRpm() const { return FloatAt(0x84u); }
        const f32& UpEngageAttackTime() const { return FloatAt(0x88u); }
        const f32& UpEngageAttackGain() const { return FloatAt(0x8Cu); }
        const f32& UpDisengageFallTime() const { return FloatAt(0x90u); }
        const f32& UpDisengageFallRpm() const { return FloatAt(0x94u); }
        const f32& RpmLfoFrequency() const { return FloatAt(0x98u); }
        const f32& RpmLfoDecayTime() const { return FloatAt(0x9Cu); }
        f32 RpmLfoAmplitude(s32 liGear) const
        {
            const s32 liClamped = liGear < 1 ? 1 : (liGear > 6 ? 6 : liGear);
            return FloatAt(0xA0u + static_cast<u32>(6 - liClamped) * 4u);
        }
        const f32& VolLfoFrequency() const { return FloatAt(0xB8u); }
        const f32& VolLfoDecayTime() const { return FloatAt(0xBCu); }
        f32 VolLfoAmplitude(s32 liGear) const
        {
            const s32 liClamped = liGear < 1 ? 1 : (liGear > 6 ? 6 : liGear);
            return FloatAt(0xC0u + static_cast<u32>(6 - liClamped) * 4u);
        }
        const f32& DownEngageRiseTime() const { return FloatAt(0xD8u); }
        const f32& DownEngageRiseRpm() const { return FloatAt(0xDCu); }
        const f32& DownEngageFallTime() const { return FloatAt(0xE0u); }
        const f32& DownEngageFallRpm() const { return FloatAt(0xE4u); }
        const f32& DownDisengageFallTime() const { return FloatAt(0xE8u); }
        const f32& DownDisengageFallRpm() const { return FloatAt(0xECu); }

    private:
        const f32& FloatAt(u32 luOffset) const
        {
            // The layout area is untyped attribute data; ARTIST reads each field at a fixed offset from the instance's
            // layout pointer (lwz r30,0x4c(r31) then lfs f12,0x84(r30), 0x826CC610 / 0x826CC688).
            // Cast evidence: the untyped layout data read at a fixed offset, as above.
            return *reinterpret_cast<const f32*>(static_cast<const u8*>(GetLayoutPointer()) + luOffset);
        }

        const Matrix44& MatrixAt(u32 luOffset) const
        {
            // Cast evidence: as FloatAt; the curve is the matrix at layout offset 0 (ARTIST 0x826CC628..0x826CC638 lvx128 rows).
            return *reinterpret_cast<const Matrix44*>(static_cast<const u8*>(GetLayoutPointer()) + luOffset);
        }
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
