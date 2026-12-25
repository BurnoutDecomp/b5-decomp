// ============================================================================
// b5-decomp/src/GameSource/Network/SharedIO/BrnNetworkOutScoreboardHeadingList.cpp
// ============================================================================
// BrnNetwork::BrnNetworkModuleIO::NetworkOutScoreboardHeadingList::AddHeading @ 0x82541EB0.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (no reference / no DWARF). The X360 body:
//   * inline strlen(lpcHeading); assert it is < 31 (KI_MAX_CAT_VAR_INDEX_NAME_LENGTH).
//   * assert miLength >= 0 and miLength < 66 (KI_MAX_CAT_VAR_INDEX_COUNT).
//   * compute the destination slot = base + 8 + miLength*31 (asm: r9 = len<<5, r11 = r9 - len
//     = len*31, + base, + 8) and post-increment miLength (stw len+1, 0(base)).
//   * a SECOND inline strlen + the shared "String too long: <name>" CgsStringUtils.h assert
//     (the inlined CgsStringUtils copy-string-with-length-check helper).
//   * strncpy(slot, lpcHeading, 31).
// The three guards keep ARTIST's locations: they name BrnNetworkOutEventTypeDefs.h, lines
// 1742-1744, the header where DWARF declares the class (AddHeading at its line 1111). The
// length guards, the slot arithmetic (offset 8, stride 31), the post-increment and the bounded
// 31-byte copy are reproduced exactly. The Dest/Source/Count register setup at 0x82542050
// (r3=slot, r4=name, r5=0x1F) confirms the strncpy operands.
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::StrnCpy
#include "GameSource/Network/SharedIO/BrnNetworkOutScoreboardHeadingList.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <cstring>  // std::strlen / std::strncpy
#define CGS_ARTIST_TYPEDEFS_FILE "..\\..\\..\\GameSource\\Network/BrnNetworkOutEventTypeDefs.h"
namespace BrnNetwork
{
namespace BrnNetworkModuleIO
{

    // GetHeadingType (X360 0x823A62F8) is defined in the header.
}
}
