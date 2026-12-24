#pragma once

// ===================================================================================
// BrnGui::GuiEventNetworkGameParams  -- owning header
//   b5-decomp/src/GameSource/Gui/Events/BrnGuiEventNetworkGameParams.h
//
// The network "game parameters" GUI event: the 10-round event list (one
// SpecificGameModeEventInterface::Event per round) followed by the scalar match
// options. AddGuiEvent<GuiEventNetworkGameParams> @0x823CFA88 wires it as
// AddEvent(&event, 257, 480) -- the payload is exactly 480 bytes.
//
// LAYOUT (corrected in the OnlineGameRoomPlayerInfo keystone, wave H). The Dec-07
// DWARF forward-declares this type, but the DWARF of its Create-flow twin
// (GuiEventNetworkCreateGame, BrnGuiEventTypeDefs.h:3222) carries the identical field
// row, and the X360 arbitrates every offset:
//   * Construct @0x824820C8's record loop anchors r3+0x24 with stride 0x2C: each
//     44-byte Event's mTrafficLightTriggerId(+0x20)=-1, miNumLandmarks(+0x24)=0,
//     miEventID(+0x28)=0 -- i.e. the inlined Event::Construct(0, -1, 0, 0) with the
//     constant-0 landmark copy and bounds assert compiled out. maEvents[0] is at +0,
//     NOT at +0x20 (an earlier reconstruction misread the +0x24 anchor as a 32-byte
//     event header; that layout could not reach its own +0x1B8 scalar tail).
//   * The scalar tail offsets are pinned by OnlineGameRoomPlayerInfo, which memcpy's
//     the payload to GuiCache+0xA800 and reads meGameMode@+440 / meSecurity@+448 /
//     miNumRounds@+464 / mbRanked@+479 (and pokes meGameMode/meSecurity before
//     re-outputting the event in PerformPauseOption @0x824A5F70).
//   * Construct's tail defaults: meGameMode=10 (E_MODE_ONLINE_RACE),
//     mePreviousGameMode=18 (the ARTIST E_MODE_COUNT sentinel -- the ARTIST enum has
//     18 modes; the Dec-07 DWARF ends at 17), security/boost/vehicle-choice/time=0,
//     miNumRounds=1, miVehicleClass=9, miNumRunnerCrashes=3, all four bools true.
// ===================================================================================

#include "types.hpp"
#include "GameSource/GameState/BrnGameStateSharedIO.h"  // SpecificGameModeEventInterface::Event (44-byte round record)

#include <cstddef>   // offsetof (layout pin in _AssertLayout)

namespace BrnGui
{
    class GuiEventNetworkGameParams
    {
    public:
        // One Event per online round (== GuiCache's 10-round options mirror).
        static const s32 KI_NUM_EVENTS = 10;

        // AddGuiEvent<GuiEventNetworkGameParams> @0x823CFA88 -> AddEvent(&event, 257, 480).
        s32 GetEventType() const { return 257; }

        typedef BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event Event;

        Event maEvents[KI_NUM_EVENTS];   // +0x000 (stride 44)

        // Scalar match-option tail (X360 +0x1B8..+0x1DF; names from the
        // GuiEventNetworkCreateGame DWARF field row, offsets X360-attested).
        s32  meGameMode;           // +0x1B8 (440) GsmIO::EGameModeType    (Construct: 10)
        s32  mePreviousGameMode;   // +0x1BC (444) GsmIO::EGameModeType    (Construct: 18 == ARTIST E_MODE_COUNT sentinel)
        s32  meSecurity;           // +0x1C0 (448) BrnNetwork::EBrnGameSecurity (0 public / 1 private / 2 closed; Construct: 0)
        s32  meBoostType;          // +0x1C4 (452) BrnNetwork::EBoostType  (Construct: 0)
        s32  meVehicleChoice;      // +0x1C8 (456) BrnNetwork::EVehicleChoice (Construct: 0)
        s32  miTimeLimit;          // +0x1CC (460)                          (Construct: 0)
        s32  miNumRounds;          // +0x1D0 (464)                          (Construct: 1)
        s32  miVehicleClass;       // +0x1D4 (468)                          (Construct: 9)
        s32  miNumRunnerCrashes;   // +0x1D8 (472)                          (Construct: 3)
        bool mbInfiniteBoost;      // +0x1DC (476)                          (Construct: true)
        bool mbTrafficOn;          // +0x1DD (477)                          (Construct: true)
        bool mbTrafficCheckingOn;  // +0x1DE (478)                          (Construct: true)
        bool mbRanked;             // +0x1DF (479)                          (Construct: true)

        // Default-construct the event (@0x824820C8; inline, after the class).
        void Construct();

    private:
        // Never called -- complete-class context. The whole record is pointer-free, so
        // the host layout must equal the X360 payload byte-for-byte (the game-room
        // screen memcpy's 480 bytes between this type and the GuiCache mirror).
        static void _AssertLayout()
        {
            CGS_STATIC_ASSERT((sizeof(Event) == 44),                                       "Event round-record stride");
            CGS_STATIC_ASSERT((offsetof(GuiEventNetworkGameParams, meGameMode) == 440),    "meGameMode @+0x1B8");
            CGS_STATIC_ASSERT((offsetof(GuiEventNetworkGameParams, meSecurity) == 448),    "meSecurity @+0x1C0");
            CGS_STATIC_ASSERT((offsetof(GuiEventNetworkGameParams, miNumRounds) == 464),   "miNumRounds @+0x1D0");
            CGS_STATIC_ASSERT((offsetof(GuiEventNetworkGameParams, mbRanked) == 479),      "mbRanked @+0x1DF");
            CGS_STATIC_ASSERT((sizeof(GuiEventNetworkGameParams) == 480),                  "the 480-byte wire payload");
        }
    };

    // @ 0x824820C8
    // DWARF BrnGuiEventTypeDefs.h:6757, header-inline: ARTIST expands it in GuiCache::Construct (0x82506044..0x825060C8).
    inline void GuiEventNetworkGameParams::Construct()
    {
        // X360 loop: anchor r3+0x24, stride 0x2C, 10 reps -- per record the stores hit
        // Event+0x20/+0x24/+0x28 == the inlined Event::Construct(0, lTriggerID, 0, 0) with
        // lTriggerID.SetInvalid() (DWARF BrnGuiEventTypeDefs.h:6757 luRoundIndex / :6758 lTriggerID).
        u32 luRoundIndex;
        BrnTraffic::LightTriggerId lTriggerID;
        lTriggerID.SetInvalid();
        for (luRoundIndex = 0; luRoundIndex < KI_NUM_EVENTS; ++luRoundIndex)
            maEvents[luRoundIndex].Construct(0, lTriggerID, 0, 0);

        // Scalar match-option tail (X360 r3+0x1B8 .. r3+0x1DF), in the PS3 line table's statement order
        // (BrnGuiEventTypeDefs.h:6766..:6778 of the inlined copy in OnlineGameOptions::ResetGameOptions);
        // ARTIST's scheduler then emits the zero stores first.
        mbRanked            = true;  // 0x1DF
        meGameMode          = 10;    // 0x1B8 (GsmIO E_MODE_ONLINE_RACE)
        mePreviousGameMode  = 18;    // 0x1BC (ARTIST E_MODE_COUNT sentinel; Dec-07 enum ends at 17)
        miTimeLimit         = 0;     // 0x1CC
        meSecurity          = 0;     // 0x1C0 (E_GAME_SECURITY public)
        miNumRounds         = 1;     // 0x1D0
        miVehicleClass      = 9;     // 0x1D4
        miNumRunnerCrashes  = 3;     // 0x1D8
        meBoostType         = 0;     // 0x1C4
        meVehicleChoice     = 0;     // 0x1C8
        mbInfiniteBoost     = true;  // 0x1DC
        mbTrafficOn         = true;  // 0x1DD
        mbTrafficCheckingOn = true;  // 0x1DE
    }
}
