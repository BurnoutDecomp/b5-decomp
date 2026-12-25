#pragma once

// ===========================================================================
// EATech Apt -- AptDate: the ActionScript Date object.
//
// AptDate : AptObject -- a scriptable AS object (it carries named members + a
// prototype through its AptObject / AptValueWithHash base). The X360 ARTIST.XEX
// exposes this class only through its destructor; the AS Date methods
// (getFullYear/getMonth/getTime/setTime/...) are native VM methods driven by the
// ActionScript interpreter and live in their own (not-yet-reconstructed) TUs, so
// they are not declared here -- this is an honest minimal owning header for what
// the X360 build attests rather than a fabricated Date surface.
//
// SHAPE from the X360 ARTIST.XEX:
//     AptDate::~AptDate                       @ 0x82AF2AA0
//     AptDate::`vector deleting destructor'   @ 0x82AF2AB0 (compiler thunk -- dropped)
//
// LAYOUT: AptDate adds NO data members of its own -- the asm proves
// sizeof(AptDate) == sizeof(AptObject) == 32: the scalar-deleting path frees with
// `AptObject::operator delete(this, 32)` and the vector-deleting path strides the
// element array by 0x20 (slwi r10, r11, 5). So AptDate == AptObject + the AptVFT_Date
// vtable identity.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptExport.h"
#include "SDKs/EATech/include/Apt/AptObject.h"

struct AptDate : public AptObject
{
    // dtor @0x82AF2AA0 -- resets the AptDate vtable then chains to ~AptObject.
    // AptDate owns no members, so the body is empty (the AptValueWithHash member
    // destructor tears down the property hash; the vtable store + base chain are
    // compiler-emitted). Declared virtual to override the AptValue vtable slot.
    APT_EXPORT virtual ~AptDate() {}

    // The seven parts of a script date are converted and dropped (0x82B082F0..0x82B083CC).
    AptDate(int /*nYear*/, int /*nMonth*/, int /*nDay*/, int /*nHours*/, int /*nMinutes*/, int /*nSeconds*/, int /*nMilliseconds*/)
        : AptObject(AptVFT_Date, 8)
    {
    }
};
