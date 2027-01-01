#pragma once

// Attrib::Gen::presentationactionlist -- generated AttribSys class (a presentation
// effect's action list). The generated accessor / `using Instance::...` API is inlined
// away at the call sites, so the constructor is the only presentationactionlist entry
// point the X360 ledger attests (same minimal-recon convention as the sibling generated
// classes iceanim / surfacelist / debrisparams / physicsvehiclebaseattribs). Derives from
// Attrib::Instance.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::presentationactionlist::presentationactionlist @ 0x8269E208
//
// called by BrnSound::Logic::PresentationEffect::PresentationEffect.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"
#include "GameSource/AttribSys/Generated/attrib_private.h"
#include "GameSource/AttribSys/Enums/PresentationAction.h"

namespace Attrib
{
namespace Gen
{
    class presentationactionlist : private Instance
    {
    public:
        // DWARF presentationactionlist.h:148..:165, the class's layout, each array behind its Private header. The offsets
        // are ARTIST's (CalculateDataOffsets 0x82687E04 / 0x82687E4C, Resolve 0x82687990), 0x1D48 bytes in all.
        struct _LayoutStruct
        {
            Private _Array_ScreenIds;              // +0x0000
            s64     ScreenIds[256];                // +0x0008
            Private _Array_CustomStringIds;        // +0x0808
            s64     CustomStringIds[256];          // +0x0810
            Private _Array_ContentSpecNames;       // +0x1010
            u32     ContentSpecNames[256];         // +0x1018
            Private _Array_Actions;                // +0x1418
            AttribSys::Enums::PresentationAction::PresentationAction Actions[256];   // +0x1420
            Private _Array_SpliceIndicies;         // +0x1820
            u16     SpliceIndicies[256];           // +0x1828
            Private _Array_MixerOutputs;           // +0x1A28
            u8      MixerOutputs[256];             // +0x1A30
            Private _Array_ChokeGroups;            // +0x1B30
            u8      ChokeGroups[256];              // +0x1B38
            Private _Array_Behaviours;             // +0x1C38
            u8      Behaviours[256];               // +0x1C40
            u16     NumOfActions;                  // +0x1D40
        };
        CGS_STATIC_ASSERT((sizeof(_LayoutStruct) == 0x1D48), "presentationactionlist layout 0x1D48 bytes");

        explicit presentationactionlist(Collection* lpCollection = 0, void* lpOwner = 0);
        explicit presentationactionlist(const RefSpec& lrRefSpec, void* lpOwner = 0)
            : Instance(lrRefSpec, lpOwner) {}

        // DWARF presentationactionlist.h:160 `Attribute::Key ClassKey()`: the class key PresentationEffect::Attach
        // passes as an immediate (ARTIST 0x8269E2C8 / 0x8269E2DC / 0x8269E2E4 build 0x781A45228B2D1E2F).
        static const u64 KU_CLASS_KEY = 0x781A45228B2D1E2FULL;

        // DWARF presentationactionlist.h:217 `void ChangeWithDefault(const Attrib::RefSpec&)`: the attested base
        // Attrib::Instance::ChangeWithDefault (ARTIST 0x8280D258), re-published here.
        void ChangeWithDefault(const RefSpec& lrRefSpec)
        {
            Instance::ChangeWithDefault(lrRefSpec);
        }

        // DWARF presentationactionlist.h:220 `void ChangeWithDefault(Attribute::Key)`: FindCollectionWithDefault over
        // the class key and the given collection key, then Instance::Change (PresentationEffect::Attach 0x8269E2FC /
        // 0x8269E30C: `bl Attrib::FindCollectionWithDefault`, `bl Attrib::Instance::Change`). The PS3 body of the
        // inlined call names the result `CollectionWithDefault`, as surfacelist's out-of-line copy does.
        void ChangeWithDefault(u64 luCollectionKey)
        {
            Collection* lpCollectionWithDefault = FindCollectionWithDefault(KU_CLASS_KEY, luCollectionKey);
            Change(lpCollectionWithDefault);
        }

        // DWARF presentationactionlist.h:250 `unsigned int Num_Actions() const`: the Actions array's length.
        u32 Num_Actions() const;
        // DWARF presentationactionlist.h:337 `const UInt16 & NumOfActions() const`: the u16 attribute at +0x1D40
        // (PresentationEffect::Attach 0x8269E310 and CalculateDataOffsets 0x82687E04 read `lhz 0x1d40`).
        const u16& NumOfActions() const;
        // DWARF presentationactionlist.h:247 `const PresentationAction & Actions(unsigned int) const`:
        // the element at +0x1420 + 4 * index, DefaultDataArea(4) past the array's length.
        const AttribSys::Enums::PresentationAction::PresentationAction& Actions(u32 luIndex) const;
        // The other array attributes, each its element by reference or the shared default (DWARF :262 / :277 / :292 / :307 /
        // :322 / :349 / :364), expanded in PresentationEffect::Resolve (ARTIST 0x82687990).
        const s64& ScreenIds(u32 luIndex) const;
        const s64& CustomStringIds(u32 luIndex) const;
        const u32& ContentSpecNames(u32 luIndex) const;
        const u16& SpliceIndicies(u32 luIndex) const;
        const u8&  MixerOutputs(u32 luIndex) const;
        const u8&  ChokeGroups(u32 luIndex) const;
        const u8&  Behaviours(u32 luIndex) const;
    };

    // X360 @0x8269E208: chain the Instance ctor, assert the collection's class is
    // ClassName::presentationactionlist (skipping the assert when the class is unset/0),
    // then give the instance a default data area (0x1D48 bytes) if it has none.
    inline presentationactionlist::presentationactionlist(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_PRESENTATIONACTIONLIST_CLASS = 0x781A45228B2D1E2FULL; // ARTIST 0x8269E234
        if (GetClass() != KU_PRESENTATIONACTIONLIST_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_PRESENTATIONACTIONLIST_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x1D48u);
    }

    inline u32 presentationactionlist::Num_Actions() const
    {
        return static_cast<const _LayoutStruct*>(GetLayoutPointer())->_Array_Actions.GetLength();
    }

    inline const u16& presentationactionlist::NumOfActions() const
    {
        return static_cast<const _LayoutStruct*>(GetLayoutPointer())->NumOfActions;
    }

    // ARTIST CalculateDataOffsets 0x82687E4C..0x82687E70: the in-range arm falls through.
    inline const AttribSys::Enums::PresentationAction::PresentationAction& presentationactionlist::Actions(u32 luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_Actions.GetLength())
            return lp->Actions[luIndex];
        else
            return *static_cast<const AttribSys::Enums::PresentationAction::PresentationAction*>(DefaultDataArea(sizeof(AttribSys::Enums::PresentationAction::PresentationAction)));
    }

    inline const s64& presentationactionlist::ScreenIds(u32 luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_ScreenIds.GetLength())
            return lp->ScreenIds[luIndex];
        else
            return *static_cast<const s64*>(DefaultDataArea(sizeof(s64)));
    }

    inline const s64& presentationactionlist::CustomStringIds(u32 luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_CustomStringIds.GetLength())
            return lp->CustomStringIds[luIndex];
        else
            return *static_cast<const s64*>(DefaultDataArea(sizeof(s64)));
    }

    inline const u32& presentationactionlist::ContentSpecNames(u32 luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_ContentSpecNames.GetLength())
            return lp->ContentSpecNames[luIndex];
        else
            return *static_cast<const u32*>(DefaultDataArea(sizeof(u32)));
    }

    inline const u16& presentationactionlist::SpliceIndicies(u32 luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_SpliceIndicies.GetLength())
            return lp->SpliceIndicies[luIndex];
        else
            return *static_cast<const u16*>(DefaultDataArea(sizeof(u16)));
    }

    inline const u8& presentationactionlist::MixerOutputs(u32 luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_MixerOutputs.GetLength())
            return lp->MixerOutputs[luIndex];
        else
            return *static_cast<const u8*>(DefaultDataArea(sizeof(u8)));
    }

    inline const u8& presentationactionlist::ChokeGroups(u32 luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_ChokeGroups.GetLength())
            return lp->ChokeGroups[luIndex];
        else
            return *static_cast<const u8*>(DefaultDataArea(sizeof(u8)));
    }

    inline const u8& presentationactionlist::Behaviours(u32 luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_Behaviours.GetLength())
            return lp->Behaviours[luIndex];
        else
            return *static_cast<const u8*>(DefaultDataArea(sizeof(u8)));
    }
}
}
