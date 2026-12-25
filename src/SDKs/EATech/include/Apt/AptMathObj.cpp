// ===========================================================================
// EATech Apt -- AptMathObj: the AS `Math` object.
// Reconstructed from the X360 ARTIST.XEX pseudocode + assembly.
//   AptMathObj::~AptMathObj @0x82AF0AD8 (the `vector deleting destructor' thunk
//   @0x82AF0AE8 is a compiler thunk -- dropped, not written).
// ===========================================================================

// XDK size optimization matches ARTIST at 0x82AF0128.

#include "SDKs/EATech/include/Apt/AptMathObj.h"

// Construct the ActionScript Math object: an AptObject of value type AptVFT_Math
// with a small property hash (the native math methods/properties are populated by
// the AS runtime, not stored as C++ members). Mirrors the sibling AS-object ctors
// (e.g. AptArray's default capacity of 8).
AptMathObj::AptMathObj() : AptObject(AptVFT_Math, 8)
{
}

