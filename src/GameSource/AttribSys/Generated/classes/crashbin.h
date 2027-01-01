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
        // DWARF crashbin.h:248..:275, the class's layout: 0x190 bytes. ARTIST BinLookupCache::Build reads the material pair at
        // +0x40 / +0x38 (0x826A86C4 / 0x826A86D0); the array accessors stand at 0x82682DF8.. and 0x82682F28..0x82683058.
        struct _LayoutStruct
        {
            Vector3     Volumes;                            // +0x000
            Vector3     Pitch;                              // +0x010
            Vector3     IntensityThreshold;                 // +0x020
            const char* mSpliceBankAsset;                   // +0x030
            u64         mMaterialB;                         // +0x038
            u64         mMaterialA;                         // +0x040
            Private     _Array_mCollisionsSmall;            // +0x048
            s32         mCollisionsSmall[20];               // +0x050
            Private     _Array_mCollisionsMedium;           // +0x0A0
            s32         mCollisionsMedium[20];              // +0x0A8
            Private     _Array_mCollisionsLarge;            // +0x0F8
            s32         mCollisionsLarge[20];               // +0x100
            f32         Priority;                           // +0x150
            f32         PhysicsImpulseNormalization_MIN;    // +0x154
            f32         PhysicsImpulseNormalization_MAX;    // +0x158
            u32         mOrientation;                       // +0x15C
            s32         mNumCollisionsSmall;                // +0x160
            s32         mNumCollisionsMedium;               // +0x164
            s32         mNumCollisionsLarge;                // +0x168
            AttribSys::Enums::eCollisionMixerSliders::eCollisionMixerSliders MixerSlider;   // +0x16C
            u32         mImpactTime;                        // +0x170
            u32         mGameModes;                         // +0x174
            u32         mFatalityFlag;                      // +0x178
            u32         mCameras;                           // +0x17C
            u32         mAction;                            // +0x180
            f32         DistanceFactor_Min;                 // +0x184
            f32         DistanceFactor_Max;                 // +0x188
        };
        CGS_STATIC_ASSERT((sizeof(_LayoutStruct) == 0x190), "crashbin layout 0x190 bytes");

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

        // DWARF :111, :119, :127. ARTIST loads the layout pointer once and keeps it across GetLength (0x82682DF8 / 0x82682E58).
        const s32& mCollisionsSmall(u32 luIndex) const
        {
            const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
            if (luIndex < lp->_Array_mCollisionsSmall.GetLength())
                return lp->mCollisionsSmall[luIndex];
            else
                return *static_cast<const s32*>(DefaultDataArea(sizeof(s32)));
        }
        const s32& mCollisionsMedium(u32 luIndex) const
        {
            const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
            if (luIndex < lp->_Array_mCollisionsMedium.GetLength())
                return lp->mCollisionsMedium[luIndex];
            else
                return *static_cast<const s32*>(DefaultDataArea(sizeof(s32)));
        }
        const s32& mCollisionsLarge(u32 luIndex) const
        {
            const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
            if (luIndex < lp->_Array_mCollisionsLarge.GetLength())
                return lp->mCollisionsLarge[luIndex];
            else
                return *static_cast<const s32*>(DefaultDataArea(sizeof(s32)));
        }

        // The generated accessors (DWARF line behind each): the slot by reference, so that a caller loads it at the point of use.
        const f32& DistanceFactor_Max() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DistanceFactor_Max; }   // :76
        const f32& DistanceFactor_Min() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DistanceFactor_Min; }   // :83
        const Vector3& IntensityThreshold() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->IntensityThreshold; }   // :90
        const u32& mAction() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mAction; }   // :97
        const u32& mCameras() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mCameras; }   // :104
        const u32& mFatalityFlag() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mFatalityFlag; }   // :135
        const u32& mGameModes() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mGameModes; }   // :142
        const u32& mImpactTime() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mImpactTime; }   // :149
        const AttribSys::Enums::eCollisionMixerSliders::eCollisionMixerSliders& MixerSlider() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MixerSlider; }   // :156
        const u64& mMaterialA() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mMaterialA; }   // :163
        const u64& mMaterialB() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mMaterialB; }   // :170
        const s32& mNumCollisionsLarge() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mNumCollisionsLarge; }   // :177
        const s32& mNumCollisionsMedium() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mNumCollisionsMedium; }   // :184
        const s32& mNumCollisionsSmall() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mNumCollisionsSmall; }   // :191
        const u32& mOrientation() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mOrientation; }   // :198
        const char* const& mSpliceBankAsset() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->mSpliceBankAsset; }   // :205
        const f32& PhysicsImpulseNormalization_MAX() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->PhysicsImpulseNormalization_MAX; }   // :212
        const f32& PhysicsImpulseNormalization_MIN() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->PhysicsImpulseNormalization_MIN; }   // :219
        const Vector3& Pitch() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Pitch; }   // :226
        const f32& Priority() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Priority; }   // :233
        const Vector3& Volumes() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Volumes; }   // :240
        using Instance::IsValid;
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
