#pragma once

// Attrib::Gen::sampletags — generated AttribSys class (per-sample-tag arrays: first/last
// sample indices + volumes, indexed by a variable-length "count"). Reconstructed from
// BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::sampletags::sampletags   @ 0x82696528  (ctor)
//   Attrib::Gen::sampletags::FirstIndices @ 0x82682AC8  (len hdr +0xD0, element (i+0x6C)*2)
//   Attrib::Gen::sampletags::LastIndices  @ 0x82682B28  (len hdr +0x88, element (i+0x48)*2)
//   Attrib::Gen::sampletags::Volumes      @ 0x82682B88  (len hdr +0,    element (i+2)*4)
//
// Each accessor is the generated bounds-checked idiom over the array's Private header: the element, or the
// shared zeroed default data area. Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "GameSource/AttribSys/Generated/attrib_private.h"   // Attrib::Private (canonical)

namespace Attrib
{
namespace Gen
{
    class sampletags : private Instance
    {
    public:
        // DWARF sampletags.h:100..:106, the class's layout (offsets: ARTIST 0x82682B88 / 0x82682B28 / 0x82682AC8).
        struct _LayoutStruct
        {
            Private _Array_Volumes;         // +0x000
            f32     Volumes[32];            // +0x008
            Private _Array_LastIndices;     // +0x088
            s16     LastIndices[32];        // +0x090
            Private _Array_FirstIndices;    // +0x0D0
            s16     FirstIndices[32];       // +0x0D8
        };
        CGS_STATIC_ASSERT((sizeof(_LayoutStruct) == 0x118), "sampletags layout 0x118 bytes");

        explicit sampletags(Collection* lpCollection = 0, void* lpOwner = 0);
        explicit sampletags(const RefSpec& lrRefSpec, void* lpOwner = 0)
            : Instance(lrRefSpec, lpOwner)
        {
            static const u64 KU_SAMPLETAGS_CLASS = 0x2D0B94349ED5019AULL; // ARTIST 0x82696554
            if (GetClass() != KU_SAMPLETAGS_CLASS && GetClass() != 0)
                AssertOnClassCheck(GetClass(), KU_SAMPLETAGS_CLASS, GetCollection());
            if (!mpAttributeData)
                mpAttributeData = DefaultDataArea(0x118u);
        }

        // DWARF sampletags.h:75 `const _LayoutStruct::Int16 & FirstIndices(unsigned int) const`: the u16 element
        // if in range, else the shared 2-byte default element.
        const s16& FirstIndices(unsigned int luIndex) const;
        // LastIndices[luIndex] as a const s16& (DWARF-attested shape) if in range, else
        // the shared 2-byte default element.
        const s16& LastIndices(unsigned int luIndex) const;
        // DWARF sampletags.h:91 `const _LayoutStruct::Float & Volumes(unsigned int) const`: the 4-byte element
        // if in range, else the shared 4-byte default element.
        const f32& Volumes(unsigned int luIndex) const;
    };

    // Chain the Instance ctor, assert the collection's class is ClassName::sampletags,
    // then give the instance a default layout if needed. ARTIST 0x82696554 constructs the full key.
    inline sampletags::sampletags(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        static const u64 KU_SAMPLETAGS_CLASS = 0x2D0B94349ED5019AULL; // ARTIST 0x82696554
        if (GetClass() != KU_SAMPLETAGS_CLASS && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_SAMPLETAGS_CLASS, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x118u);
    }

    // ARTIST 0x82682AC8.
    inline const s16& sampletags::FirstIndices(unsigned int luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_FirstIndices.GetLength())
            return lp->FirstIndices[luIndex];
        else
            return *static_cast<const s16*>(DefaultDataArea(sizeof(s16)));
    }

    // ARTIST 0x82682B28.
    inline const s16& sampletags::LastIndices(unsigned int luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_LastIndices.GetLength())
            return lp->LastIndices[luIndex];
        else
            return *static_cast<const s16*>(DefaultDataArea(sizeof(s16)));
    }

    // ARTIST 0x82682B88.
    inline const f32& sampletags::Volumes(unsigned int luIndex) const
    {
        const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
        if (luIndex < lp->_Array_Volumes.GetLength())
            return lp->Volumes[luIndex];
        else
            return *static_cast<const f32*>(DefaultDataArea(sizeof(f32)));
    }
}
}
