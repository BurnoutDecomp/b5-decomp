#pragma once

#include "types.hpp"

#include <string.h>   // strlen (the header-inline CalculateHash(const char*))

// ===========================================================================
// CgsContainers::CgsHash -- the engine's reflected CRC-32 string/byte hash.
//   Home: GameShared/GameClasses/Containers/CgsHash.{h,cpp}
//
// Declarations for the hash entry points the X360 binary defines (bodies in
// CgsHash.cpp). GUI/text systems hash label strings through CalculateHash to key
// localised-text lookups; the path variant case- and slash-normalises first.
// ===========================================================================

namespace CgsContainers
{
namespace CgsHash
{
    // @ X360 0x828154A0 -- reflected CRC-32 over a1[0..a2) (no final inversion).
    unsigned int CalculateHash(const void* lpData, int lnSize);   // DWARF CgsHash.cpp:120

    // DWARF CgsHash.h:47 -- header-inline: hash a NUL-terminated string over its length. ARTIST expands the
    // string-length loop at the call site (UpdateComponent 0x82850B04: `mr r10,r11 ... subf ... slwi r4,r11,0` then
    // a call to the (const void*, int) form above).
    inline unsigned int CalculateHash(const char* lpcString)
    {
        return CalculateHash(lpcString, static_cast<int>(strlen(lpcString)));
    }

    // @ X360 0x828154F0 -- case/slash-normalising reflected CRC-32 over a
    // NUL-terminated path string.
    unsigned int CalculatePathHash(unsigned char* a1);
}
}
