// Attrib::Gen::burnoutcarasset -- generated AttribSys class, out-of-line function bodies.
//
//   Attrib::Gen::burnoutcarasset::burnoutcarasset(const RefSpec&, void*)  @ 0x822048F0
//
// See burnoutcarasset.h for the class shape. Follows iceanim.cpp's convention: a per-generated-class .cpp for the
// bodies that are real X360 symbols and not inline in the header.

#include "GameSource/AttribSys/Generated/classes/burnoutcarasset.h"

namespace Attrib
{
namespace Gen
{

// ============================================================================
// Attrib::Gen::burnoutcarasset::burnoutcarasset(const Attrib::RefSpec&, void*)  @ 0x822048F0
// ============================================================================
// The generated "construct over a reference spec" ctor: chain the Attrib::Instance RefSpec ctor
// (@0x8280A248, `bl` with the caller's r3..r5 untouched), assert the resolved collection is a
// `burnoutcarasset` collection (the class key 0x52B81656F3ADF675 is built in registers twice,
// 0x8220490C and 0x82204940; GetClass is called three times, GetCollection once), then give the
// instance a 0x228-byte default data area if the resolve produced no layout block
// (`lwz r11,4(this) ; li r3,0x228 ; bl DefaultDataArea ; stw r3,4(this)`). The same body as the
// Collection* sibling inlined in burnoutcarasset.h and as iceanim(const RefSpec&, void*).
burnoutcarasset::burnoutcarasset(const Attrib::RefSpec& lrRefSpec, void* lpOwner)
    : Instance(lrRefSpec, lpOwner)
{
    if (GetClass() != KU_BURNOUTCARASSET_CLASS_KEY && GetClass() != 0)
        AssertOnClassCheck(GetClass(), KU_BURNOUTCARASSET_CLASS_KEY, GetCollection());
    SetDefaultLayout(0x228u);
}

}
}
