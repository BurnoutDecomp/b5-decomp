// BrnPreRaceMessagesComponent.cpp (DWARF BrnPreRaceMessagesComponent.cpp), a member of ARTIST's GUI component unit.
//
// Nothing in ARTIST uses a PreRaceMessagesComponent and the linker removed every function of this file, but it keeps the file's constants:
// 0x8204B858..0x8204B877 in the unit's block, between BrnInGameMessagesComponent.cpp's and BrnNorthIndicator.cpp's.
// The PS3 build still holds the functions (0x39B538, 0x3B8B54..0x3B9ABC); they are declared in the header and not written here.
#include "GameSource/Gui/Flow/PreEvent/Components/BrnPreRaceMessagesComponent.h"

namespace BrnGui
{
    const char PreRaceMessagesComponent::KAC_TITLE_TEXTFIELD[13]    = "Title_txt_mc";      // :29, 0x8204B858
    const char PreRaceMessagesComponent::KAC_SUBTITLE_TEXTFIELD[16] = "Subtitle_txt_mc";   // :30, 0x8204B868
}
