#include "GameShared/GameClasses/Gui/CgsGuiEventLocalisedTextPointerRemoved.h"
#include "GameShared/GameClasses/Containers/CgsHash.h"   // CgsContainers::CgsHash::CalculateHash
#include <cstring>

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsGui::GuiEventLocalisedTextPointerRemoved::IsThisTheRemovedString @ 0x82541B38
//   CgsGui::GuiEventLocalisedTextPointerRemoved::SetStringRemoved       @ 0x828467E0
//
// Both walk lpacString to its NUL to measure its length (the asm's
// `while (*p++);` then `len = p - str - 1`), hash the bytes [str, str+len) with the
// container CRC-32 (CgsContainers::CgsHash::CalculateHash), and either store the
// hash (SetStringRemoved) or compare it to the stored id (IsThisTheRemovedString).
// CalculateHash takes a mutable char*; the strings here are read-only ids so the
// cast is harmless (the hash never writes through the pointer).

namespace CgsGui
{

// DWARF CgsGuiEventTypeDefs.h:459 `void SetStringRemoved(const char* lpcStringRemoved)` (no locals): the hash is
// stored, nothing is returned (ARTIST 0x82846820: `stw r3,0(r31)` then the epilogue). The length is the inlined
// strlen loop (0x828467F8..0x8284680C).
void GuiEventLocalisedTextPointerRemoved::SetStringRemoved(const char* lpcStringRemoved)
{
    muStringHash = CgsContainers::CgsHash::CalculateHash(lpcStringRemoved,
                                                         static_cast<s32>(std::strlen(lpcStringRemoved)));
}

// DWARF CgsGuiEventTypeDefs.h:467 local `uint32_t luHash`.
bool GuiEventLocalisedTextPointerRemoved::IsThisTheRemovedString(const char* lpcStringRemoved) const
{
    const u32 luHash = CgsContainers::CgsHash::CalculateHash(lpcStringRemoved,
                                                             static_cast<s32>(std::strlen(lpcStringRemoved)));
    // The stored id is the left operand of the compare (ARTIST 0x82541B7C: the cntlzw test input is the difference taken as hash - stored).
    return muStringHash == luHash;
}

}
