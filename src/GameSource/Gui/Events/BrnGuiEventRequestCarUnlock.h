#pragma once

#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"
#include "GameShared/GameClasses/Core/CgsID.h"

namespace BrnGui
{
    // DWARF BrnGuiEventTypeDefs.h:509: the sponsor-code screen asks for a car unlock. ARTIST keeps the id (0x4E, 0x824CD68C)
    // and posts the 24-byte wrapped record (size 8, id 78, offset 16, the car id; 0x824CD664..0x824CD694).
    struct GuiRequestCarUnlockEvent : public CgsGui::GuiEvent<78>
    {
        CgsID mCarModelId;   // h:511
    };
}
