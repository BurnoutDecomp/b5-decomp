#pragma once

#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"

namespace BrnGui
{
    // DWARF BrnGuiEventTypeDefs.h:4194: the request to play one voice-over line, id 466 on the X360 (461 on PS3).
    // The one payload member is the interned playback name (BrnGuiEventTypeDefs.h:4196), a four-byte hash word:
    // StateInterface::OutputGuiEvent<GuiEventAudioVoiceOver> is ARTIST 0x824C3178 ({ 4, 466, 12 } and the hash).
    struct GuiEventAudioVoiceOver : public CgsGui::GuiEvent<466>
    {
        CgsSound::Playback::Name mVoiceOverName;   // h:4196
    };
}
