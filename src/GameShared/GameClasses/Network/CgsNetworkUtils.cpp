#include "GameShared/GameClasses/Network/CgsNetworkUtils.h"

#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::SPrintf
#include "GameShared/GameClasses/Core/CgsAssert.h"         // CGS_ASSERT

#include <cstdio>   // sscanf

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   (CgsNetwork network utilities)
//
//   IPAddressIntToString @ 0x8286EFF8:
//     The asm unpacks the packed address into four unsigned bytes:
//       b0 = liIPAddress >> 24            (srwi r4,24)
//       b1 = (liIPAddress >> 16) & 0xFF   (srawi r4,0x10 ; clrlwi ,24)
//       b2 = (liIPAddress >>  8) & 0xFF   (srawi r4,8    ; clrlwi ,24)
//       b3 =  liIPAddress        & 0xFF   (clrlwi r4,24)
//     asserts each byte is in [0, 255] (the masks make that vacuously true -- the
//     CGS_ASSERT substitution preserves the eight original range checks at lines
//     0x96..0x9D), then formats "%d.%d.%d.%d" into a 16-byte buffer via
//     CgsCore::SPrintf(buffer, 16, "%d.%d.%d.%d", b0, b1, b2, b3).
//
//   There is no IPAddressStringToInt: neither ARTIST, the DWARF header nor the PS3 export holds a function of that name,
//   and nothing calls it; the PC-era parser that stood here, with its eight plain asserts, is removed.

namespace CgsNetwork
{
    // IPAddressIntToString is header-inline (DWARF CgsNetworkUtils.h:125); see CgsNetworkUtils.h.

}
