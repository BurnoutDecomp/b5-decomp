// ===================================================================================
// BrnGui::GuiEventNetworkGameParams  -- implementation
//   class:BrnGui::GuiEventNetworkGameParams
//
// Construct @ 0x824820C8
//   Reset each of the 10 round Events (the X360 loop is the inlined
//   Event::Construct(0, -1, 0, 0): trigger id -1, landmark count 0, event id 0 --
//   the constant-0 landmark copy and its bounds assert compile out), then seed the
//   scalar match-option tail with the default online-match parameters.
//   Reconstructed store-for-store from the X360 pseudocode/asm; the field
//   identification is the wave-H layout correction (see the header banner).
// ===================================================================================
#include "GameSource/Gui/Events/BrnGuiEventNetworkGameParams.h"

namespace BrnGui
{
    // Construct (ARTIST 0x824820C8) is header-inline: DWARF BrnGuiEventTypeDefs.h:6757..:6778, expanded in GuiCache::Construct.
}
