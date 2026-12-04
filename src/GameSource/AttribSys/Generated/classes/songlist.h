#pragma once

// Attrib::Gen::songlist — generated AttribSys class (the music "song list" attribute
// schema, consumed by BrnSound::Module::Io::EaTraxHelper and BrnSound::Logic::MusicEffect).
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::songlist::Songs     @ 0x82683998
//   Attrib::Gen::songlist::songlist  @ 0x82697978  (ctor — see note below)
//
// The X360 build inlines the generated `using Instance::…` API away; Songs is the one
// real array accessor recovered in this wave. Derives (privately) from Attrib::Instance,
// matching the committed sibling generated classes (song/surfacelist/propscrashbinlist/
// debrisparams).
//
// Both functions are now fully attested and bodied. The ctor @0x82697978 was recovered in
// a later wave (its asm chains the Attrib::Instance base ctor via sub_8280A248, checks the
// class key 0x7C94BB46, then defaults a 0x970-byte data area) and mirrors the committed
// sibling song::song exactly.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "GameSource/AttribSys/Generated/attrib_private.h"   // Attrib::Private (canonical)
#include "types.hpp"

namespace Attrib
{
namespace Gen
{
    class songlist : private Instance
    {
    public:
        // ctor @ 0x82697978 — chain the Attrib::Instance base ctor, assert the collection's
        // class is ClassName::songlist (skipping the assert when the class is unset/0), then
        // give the instance a default data area (0x970 bytes) if it has none.
        explicit songlist(const RefSpec& lrRefSpec, void* lpOwner = 0);

        // Bounds-checked accessor for the songlist's variable-length Song array.
        // X360 @0x82683998 (out-of-line; body in songlist.cpp). Reads mpAttributeData
        // (Instance+4), gets the array length via Attrib::Private::GetLength; if luIndex
        // (unsigned) >= length falls back to the shared zero-initialised default block
        // (one Song record, 0x18 bytes); otherwise indexes the array (stride 0x18, base +8).
        const RefSpec& Songs(u32 luIndex) const
        {
            const u8* lpData = static_cast<const u8*>(GetLayoutPointer());
            if (luIndex < reinterpret_cast<const Private*>(lpData)->GetLength())
            {
                return reinterpret_cast<const RefSpec*>(lpData + 8)[luIndex];
            }
            return *static_cast<const RefSpec*>(DefaultDataArea(sizeof(RefSpec)));
        }

        // DWARF songlist.h:75 `const Int32& NumSongs() const`: the NumSongs attribute, the Int32 that
        // follows the Songs array at +0x968 inside the 0x970-byte data area (the Songs array occupies
        // +0x00 .. +0x967: 8 + 100*0x18 == 0x968). ARTIST inlines it as a plain `lwz r, 0x968(data)`
        // (EaTraxHelper::GetNumSongs 0x82697A8C, MusicEffect::UpdateParams 0x826FEBBC) and the EaTrax
        // assert text spells the accessor ("liSongIndex < lSongList.NumSongs()").
        const s32& NumSongs() const
        {
            return *reinterpret_cast<const s32*>(static_cast<const u8*>(GetLayoutPointer()) + 0x968u);
        }
    };
}
}
