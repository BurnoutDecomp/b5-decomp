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
        // DWARF songlist.h:91..:94, the class's layout: 0x970 bytes, as the constructor's default data area.
        struct _LayoutStruct
        {
            Private _Array_Songs;    // +0x000
            RefSpec Songs[100];      // +0x008
            s32     NumSongs;        // +0x968
        };
        CGS_STATIC_ASSERT((sizeof(_LayoutStruct) == 0x970), "songlist layout 0x970 bytes");

        // ctor @ 0x82697978 — chain the Attrib::Instance base ctor, assert the collection's
        // class is ClassName::songlist (skipping the assert when the class is unset/0), then
        // give the instance a default data area (0x970 bytes) if it has none.
        explicit songlist(const RefSpec& lrRefSpec, void* lpOwner = 0);

        // DWARF songlist.h:82, ARTIST 0x82683998.
        const RefSpec& Songs(u32 luIndex) const
        {
            const _LayoutStruct* lp = static_cast<const _LayoutStruct*>(GetLayoutPointer());
            if (luIndex < lp->_Array_Songs.GetLength())
                return lp->Songs[luIndex];
            return *static_cast<const RefSpec*>(DefaultDataArea(sizeof(RefSpec)));
        }

        // DWARF songlist.h:75 `const Int32& NumSongs() const`: the NumSongs attribute, the Int32 that
        // follows the Songs array at +0x968 inside the 0x970-byte data area (the Songs array occupies
        // +0x00 .. +0x967: 8 + 100*0x18 == 0x968). ARTIST inlines it as a plain `lwz r, 0x968(data)`
        // (EaTraxHelper::GetNumSongs 0x82697A8C, MusicEffect::UpdateParams 0x826FEBBC) and the EaTrax
        // assert text spells the accessor ("liSongIndex < lSongList.NumSongs()").
        const s32& NumSongs() const
        {
            return static_cast<const _LayoutStruct*>(GetLayoutPointer())->NumSongs;
        }
    };
}
}
