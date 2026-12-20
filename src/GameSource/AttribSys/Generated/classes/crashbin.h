#pragma once

// Attrib::Gen::crashbin — generated AttribSys class (crash-bin attribute schema).
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::crashbin::crashbin @ 0x82697108
//
// The X360 build inlines the generated accessor / `using Instance::…` API away, so the
// constructor is the only crashbin function in the ledger — this is therefore a
// minimal, X360-faithful recon (class identity + ctor), same generated-ctor pattern as
// debrisparams / propscrashbinlist / surfacelist. Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "GameSource/AttribSys/Generated/attrib_private.h"
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"
#include "BrnCommonTypes.h"
#include "GameSource/AttribSys/Enums/eCollisionMixerSliders.h"

#include <cstring>

namespace Attrib
{
namespace Gen
{
    class crashbin : private Instance
    {
    public:
        static const u64 KU_CLASS_KEY = 0x3DFA53FAFE5BD9D7ull;
        // DWARF crashbin.h:16 -- the generated class-key accessor (propscrashbin.h's twin).
        // BinLookupCache::Build<crashbinlist, crashbin> @0x826A85F8 stages exactly this doubleword
        // for Attrib::FindCollection (0x826A867C..0x826A8690: lis -0x1A5 / ori 0xD9D7, lis 0x3DFA /
        // ori 0x53FA, rldimi).
        static u64 ClassKey() { return KU_CLASS_KEY; }
        static const u32 KU_LAYOUT_SIZE = 0x190u;
        // The material pair's layout-block offsets (DATA-format; they do not widen): the same
        // Build's `ld r10, 0x40(r11)` / `ld r11, 0x38(r11)` (0x826A86C4 / 0x826A86D0), which are
        // what mMaterialA() / mMaterialB() below read.
        static const u32 KU_OFFSET_MATERIAL_B = 0x38u;
        static const u32 KU_OFFSET_MATERIAL_A = 0x40u;
        static const u32 KU_OFFSET_ARRAY_SMALL_HEADER = 0x48u;
        static const u32 KU_OFFSET_ARRAY_SMALL = 0x50u;
        static const u32 KU_OFFSET_ARRAY_MEDIUM_HEADER = 0xA0u;
        static const u32 KU_OFFSET_ARRAY_MEDIUM = 0xA8u;
        static const u32 KU_OFFSET_ARRAY_LARGE_HEADER = 0xF8u;
        static const u32 KU_OFFSET_ARRAY_LARGE = 0x100u;
        static const u32 KU_OFFSET_NUM_SMALL = 0x160u;
        static const u32 KU_OFFSET_NUM_MEDIUM = 0x164u;
        static const u32 KU_OFFSET_NUM_LARGE = 0x168u;

        explicit crashbin(Collection* lpCollection = 0, void* lpOwner = 0);
        // The Key constructor resolves with the plain Attrib::FindCollection (ARTIST 0x826971E0, the
        // unnamed 0x826971B0 body BinLookupCache::Build<crashbinlist, crashbin> inlines at 0x826A867C..0x826A86B4).
        crashbin(u64 luCollectionKey, void* lpOwner)
            : Instance(FindCollection(KU_CLASS_KEY, luCollectionKey), lpOwner)
        {
            if (!mpAttributeData)
                mpAttributeData = DefaultDataArea(KU_LAYOUT_SIZE);
        }

        // DWARF crashbin.h:340 `void ChangeWithDefault(const Attrib::RefSpec&)`: the attested base
        // Attrib::Instance::ChangeWithDefault (ARTIST 0x8280D258), re-published here.
        void ChangeWithDefault(const RefSpec& lrRefSpec)
        {
            Instance::ChangeWithDefault(lrRefSpec);
        }

        const s32& mCollisionsSmall(u32 luIndex) const
        {
            return ArrayElementAt(KU_OFFSET_ARRAY_SMALL_HEADER,
                                  KU_OFFSET_ARRAY_SMALL, luIndex);
        }

        const s32& mCollisionsMedium(u32 luIndex) const
        {
            return ArrayElementAt(KU_OFFSET_ARRAY_MEDIUM_HEADER,
                                  KU_OFFSET_ARRAY_MEDIUM, luIndex);
        }

        const s32& mCollisionsLarge(u32 luIndex) const
        {
            return ArrayElementAt(KU_OFFSET_ARRAY_LARGE_HEADER,
                                  KU_OFFSET_ARRAY_LARGE, luIndex);
        }

        const s32& mNumCollisionsSmall() const { return ScalarAt(KU_OFFSET_NUM_SMALL); }

        const s32& mNumCollisionsMedium() const
        {
            return ScalarAt(KU_OFFSET_NUM_MEDIUM);
        }
        const s32& mNumCollisionsLarge() const { return ScalarAt(KU_OFFSET_NUM_LARGE); }

        const Vector3& Volumes() const { return VectorAt(0x000u); }
        const Vector3& Pitch() const { return VectorAt(0x010u); }
        const Vector3& IntensityThreshold() const { return VectorAt(0x020u); }
        // DWARF crashbin.h:205 `const Text & mSpliceBankAsset() const`: the slot by reference, so a stream site loads the pointer
        // at the point of use (ARTIST 0x826A0838 `lwz r4, 0x30(r31)`).
        const char* const& mSpliceBankAsset() const { return TextAt(0x030u); }
        const u64& mMaterialB() const { return QwordAt(0x038u); }
        const u64& mMaterialA() const { return QwordAt(0x040u); }
        // DWARF crashbin.h / propscrashbin.h declare every scalar accessor as `const T& name() const` (the generated
        // class returns the slot by reference): ARTIST's stream sites load the field at the point of use.
        const f32& Priority() const { return FloatAt(0x150u); }
        const f32& PhysicsImpulseNormalization_MIN() const { return FloatAt(0x154u); }
        const f32& PhysicsImpulseNormalization_MAX() const { return FloatAt(0x158u); }
        const u32& mOrientation() const { return DwordAt(0x15Cu); }
        // DWARF crashbin.h:511 / propscrashbin.h:511: `const eCollisionMixerSliders& MixerSlider() const`,
        // read straight from the layout (ARTIST `lwz r11, 0x16C(r11)`, BinLookupCache's sibling InitWork).
        const AttribSys::Enums::eCollisionMixerSliders::eCollisionMixerSliders& MixerSlider() const
        {
            return *reinterpret_cast<const AttribSys::Enums::eCollisionMixerSliders::eCollisionMixerSliders*>(
                LayoutBytes() + 0x16Cu);
        }
        const u32& mImpactTime() const { return DwordAt(0x170u); }
        const u32& mGameModes() const { return DwordAt(0x174u); }
        const u32& mFatalityFlag() const { return DwordAt(0x178u); }
        const u32& mCameras() const { return DwordAt(0x17Cu); }
        const u32& mAction() const { return DwordAt(0x180u); }
        const f32& DistanceFactor_Min() const { return FloatAt(0x184u); }
        const f32& DistanceFactor_Max() const { return FloatAt(0x188u); }
        using Instance::IsValid;

    private:
        const u8* LayoutBytes() const
        {
            return static_cast<const u8*>(GetLayoutPointer());
        }
        const s32& ScalarAt(u32 luOffset) const
        {
            return *reinterpret_cast<const s32*>(LayoutBytes() + luOffset);
        }
        const u32& DwordAt(u32 luOffset) const
        {
            return *reinterpret_cast<const u32*>(LayoutBytes() + luOffset);
        }
        const f32& FloatAt(u32 luOffset) const
        {
            return *reinterpret_cast<const f32*>(LayoutBytes() + luOffset);
        }
        const u64& QwordAt(u32 luOffset) const
        {
            return *reinterpret_cast<const u64*>(LayoutBytes() + luOffset);
        }
        const Vector3& VectorAt(u32 luOffset) const
        {
            return *reinterpret_cast<const Vector3*>(LayoutBytes() + luOffset);
        }
        const char* const& TextAt(u32 luOffset) const
        {
            return *reinterpret_cast<const char* const*>(LayoutBytes() + luOffset);
        }
        const s32& ArrayElementAt(u32 luHeaderOffset, u32 luElementsOffset,
                                  u32 luIndex) const
        {
            // ARTIST 0x82682DF8 / 0x82682E58 load mpAttributeData once (`lwz r30,4(r3)`) and keep it across
            // the Private::GetLength call, so the layout pointer is a local, as the generated accessor reads it.
            const u8* lpLayout = LayoutBytes();
            const Private* lpHeader = reinterpret_cast<const Private*>(lpLayout + luHeaderOffset);
            if (luIndex < lpHeader->GetLength())
                return reinterpret_cast<const s32*>(lpLayout + luElementsOffset)[luIndex];
            else
                return *static_cast<const s32*>(DefaultDataArea(sizeof(s32)));
        }
    };

    // Chain the Instance ctor, assert the collection's class is ClassName::crashbin,
    // then give the instance a default data area (0x190 bytes) if it has none.
    inline crashbin::crashbin(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {

        if (GetClass() != KU_CLASS_KEY && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_CLASS_KEY, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(KU_LAYOUT_SIZE);
    }
}
}
