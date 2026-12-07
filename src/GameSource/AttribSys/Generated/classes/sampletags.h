#pragma once

// Attrib::Gen::sampletags — generated AttribSys class (per-sample-tag arrays: first/last
// sample indices + volumes, indexed by a variable-length "count"). Reconstructed from
// BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::sampletags::sampletags   @ 0x82696528  (ctor)
//   Attrib::Gen::sampletags::FirstIndices @ 0x82682AC8  (len hdr +0xD0, element (i+0x6C)*2)
//   Attrib::Gen::sampletags::LastIndices  @ 0x82682B28  (len hdr +0x88, element (i+0x48)*2)
//   Attrib::Gen::sampletags::Volumes      @ 0x82682B88  (len hdr +0,    element (i+2)*4)
//
// Each accessor reads the variable-length array's element count via
// Attrib::Private::GetLength() over the length-prefixed sub-block at a per-array byte
// offset into the instance data (mpAttributeData, Instance +4), and returns either the
// element at the attested stride or the shared zeroed DefaultDataArea fallback (X360-
// faithful: the generated accessor never returns nullptr). Element field layout is not
// attested — only the strides. Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "GameSource/AttribSys/Generated/attrib_private.h"   // Attrib::Private (canonical)

namespace Attrib
{
namespace Gen
{
    class sampletags : private Instance
    {
    public:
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

    // X360 @0x82682AC8: length = GetLength(mpAttributeData+0xD0); in range ->
    // mpAttributeData + 2*(luIndex+108) [= +0xD8 + 2*luIndex]; else DefaultDataArea(2).
    inline const s16& sampletags::FirstIndices(unsigned int luIndex) const
    {
        u8* lpData = static_cast<u8*>(GetLayoutPointer());
        if (luIndex < reinterpret_cast<const Private*>(lpData + 0xD0)->GetLength())
            return *reinterpret_cast<const s16*>(lpData + 2 * (luIndex + 108));
        else
            return *static_cast<const s16*>(DefaultDataArea(2u));
    }

    // X360 @0x82682B28: length = GetLength(mpAttributeData+0x88); in range -> element at
    // byte offset (luIndex+0x48)*2 [= +0x90 + 2*luIndex]; else the shared 2-byte default.
    // The x2 stride applies to the WHOLE (index+0x48): element 0 sits at 0x90, not 0x48.
    inline const s16& sampletags::LastIndices(unsigned int luIndex) const
    {
        u8* lpData = static_cast<u8*>(mpAttributeData);
        if (luIndex < reinterpret_cast<const Private*>(lpData + 0x88)->GetLength())
            return *reinterpret_cast<const s16*>(lpData + (luIndex + 0x48) * 2);
        else
            return *static_cast<const s16*>(DefaultDataArea(2u));
    }

    // X360 @0x82682B88: length = GetLength(mpAttributeData+0); in range -> mpAttributeData
    // + 4*(luIndex+2) [= +8 + 4*luIndex]; else DefaultDataArea(4).
    inline const f32& sampletags::Volumes(unsigned int luIndex) const
    {
        u8* lpData = static_cast<u8*>(mpAttributeData);
        if (luIndex < reinterpret_cast<const Private*>(lpData)->GetLength())
            return *reinterpret_cast<const f32*>(lpData + 4 * (luIndex + 2));
        else
            return *static_cast<const f32*>(DefaultDataArea(4u));
    }
}
}
