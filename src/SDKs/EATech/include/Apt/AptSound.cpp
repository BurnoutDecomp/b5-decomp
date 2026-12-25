// ===========================================================================
// EATech Apt -- AptSound: the AS `Sound` object.
// Reconstructed from the X360 ARTIST.XEX pseudocode + assembly.
//   AptSound::~AptSound @0x82AF1690 (the `vector deleting destructor' thunk
//   @0x82AF16A0 is a compiler thunk -- dropped, not written).
// ===========================================================================

// XDK size optimization matches ARTIST at 0x82AF0128.

#include "SDKs/EATech/include/Apt/AptSound.h"

// Construct the ActionScript Sound object: an AptObject of value type AptVFT_Sound
// with a small property hash (the native sound methods/properties are populated by
// the AS runtime, not stored as C++ members). Mirrors the sibling AS-object ctors
// (e.g. AptArray's / AptMathObj's default capacity of 8).
AptSound::AptSound() : AptObject(AptVFT_Sound, 8)
{
}

