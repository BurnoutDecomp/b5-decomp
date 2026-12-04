// Attrib::Gen::songlist -- generated AttribSys class, out-of-line function bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::songlist::Songs     @ 0x82683998
//   Attrib::Gen::songlist::songlist  @ 0x82697978  (ctor)
// See songlist.h for the class shape. Both are real out-of-line X360 functions; they
// live here (not inline in the header) so this TU has a translation unit and mirrors
// the committed generated-class convention (a per-class .cpp for the out-of-line bodies).

#include "GameSource/AttribSys/Generated/classes/songlist.h"
#include <cstring>

namespace Attrib
{
namespace Gen
{

// ARTIST 0x82697988 invokes the RefSpec base overload before the class and layout checks.
songlist::songlist(const RefSpec& lrRefSpec, void* lpOwner)
    : Instance(lrRefSpec, lpOwner)
{
    static const u64 KU_SONGLIST_CLASS = 0x8E28B14A7C94BB46ULL; // ARTIST 0x826979A4
    if (GetClass() != KU_SONGLIST_CLASS && GetClass() != 0)
        AssertOnClassCheck(GetClass(), KU_SONGLIST_CLASS, GetCollection());
    SetDefaultLayout(0x970u);
}

}
}

