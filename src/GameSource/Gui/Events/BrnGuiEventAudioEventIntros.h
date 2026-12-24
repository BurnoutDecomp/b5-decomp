#pragma once

#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"
#include "GameShared/GameClasses/Core/CgsID.h"
#include "GameSource/Gui/BrnGuiShared.h"                  // BrnGui::ECompassPoints
#include "GameSource/GameState/BrnGameStateSharedIO.h"    // BrnGameState::GameStateModuleIO::EGameModeType

namespace BrnGui
{
    // DWARF BrnGuiEventTypeDefs.h:4150: the pre-race description record the PreRaceFlyByState workers post, GuiEvent<459>
    // on PS3 and id 464 on the X360. The event object is the 24-byte payload (the AddEvent record is 40 bytes with the
    // 16-byte output wrapper header, ARTIST OutputGuiEvent<GuiEventAudioEventIntros> 0x826DF698). The PS3 member order
    // is meCompassDirection, mDestinationLandmarkID, meGameMode, muPlayerHasWonGameModeCount, mbIsJunctionAlreadyWon,
    // miPlayerRank; the X360 record puts the 64-bit landmark id first (SetRaceDescription 0x824C6E90 stores it at
    // record +16, the direction at +24, the mode at +28, the played count at +32, the flag byte at +36 and the rank
    // byte at +37, the same in the other four workers), so the members follow the X360 offsets. DWARF lists no
    // constructor for the type.
    // Class key: ARTIST mangles it `V` (AddEvent<Message<GuiEventAudioEventIntros>> 0x826DF698).
    class GuiEventAudioEventIntros : public CgsGui::GuiEvent<464>
    {
    public:
        CGS_ALIGN(8) CgsID mDestinationLandmarkID;   // payload +0  (record +16, h:4153)
        ECompassPoints   meCompassDirection;         // payload +8  (record +24, h:4152)
        BrnGameState::GameStateModuleIO::EGameModeType meGameMode;   // payload +12 (record +28, h:4154)
        u32              muPlayerHasWonGameModeCount;                // payload +16 (record +32, h:4155)
        bool             mbIsJunctionAlreadyWon;                     // payload +20 (record +36, h:4156)
        s8               miPlayerRank;                               // payload +21 (record +37, h:4157)
    };
    CGS_STATIC_ASSERT((sizeof(GuiEventAudioEventIntros) == 24), "the id-464 payload is 24 bytes (40 with the wrapper header)");
}
