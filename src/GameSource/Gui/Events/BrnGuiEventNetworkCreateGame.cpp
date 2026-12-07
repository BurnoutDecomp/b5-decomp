// ===================================================================================
// BrnGui::GuiEventNetworkCreateGame  -- implementation
//   class:BrnGui::GuiEventNetworkCreateGame
//
//   Construct          @0x82481F50
//   SetFromGameParams  @0x82481FC8
//
// Reconstructed store-for-store from the X360 pseudocode/asm. Member access is by name;
// the per-event records reuse the committed mode-event Event type by name.
// ===================================================================================
#include "GameSource/Gui/Events/BrnGuiEventNetworkCreateGame.h"

namespace BrnGui
{
    // @0x82481F50
    void GuiEventNetworkCreateGame::Construct()
    {
        // X360 record loop: anchor r3+0x24, stride 0x2C, 10 reps. Per record the X360 writes
        // trigger(+0x20) = -1, numLandmarks(+0x24) = 0, eventID(+0x28) = 0 and leaves the
        // landmark block (+0x00..+0x1F) untouched. Constructing each Event with id 0,
        // trigger 0xFFFFFFFF and zero landmarks reproduces exactly those three tail stores
        // (the landmark copy loop is empty for numLandmarks == 0).
        // The locals mirror GuiEventNetworkGameParams::Construct's (DWARF BrnGuiEventTypeDefs.h:6757 /
        // :6758): the DWARF dumps hold no entry for this Construct (fully inlined on the PS3 build),
        // and ARTIST's loop is the same inlined Event::Construct(0, lTriggerID, 0, 0).
        u32 luRoundIndex;
        BrnTraffic::LightTriggerId lTriggerID;
        lTriggerID.SetInvalid();
        for (luRoundIndex = 0; luRoundIndex < KI_NUM_EVENTS; ++luRoundIndex)
        {
            maEvents[luRoundIndex].Construct(0, lTriggerID, 0, 0);
        }

        // Scalar option block (+0x1B8 .. +0x1DF). The PS3 build holds no body of this Construct (it is inlined), so
        // the statement order is the one that reproduces ARTIST's emission: the sibling GuiEventNetworkGameParams::
        // Construct's order (PS3 line table, BrnGuiEventTypeDefs.h:6766..:6778) with the four zero defaults
        // (security, boost type, vehicle choice, time limit) written together in declaration order.
        mbRanked            = true;   // 0x1DF
        meGameMode          = 10;     // 0x1B8
        mePreviousGameMode  = 18;     // 0x1BC
        miNumRounds         = 1;      // 0x1D0
        miVehicleClass      = 9;      // 0x1D4
        miNumRunnerCrashes  = 3;      // 0x1D8
        meSecurity          = 0;      // 0x1C0
        meBoostType         = 0;      // 0x1C4
        meVehicleChoice     = 0;      // 0x1C8
        miTimeLimit         = 0;      // 0x1CC
        mbInfiniteBoost     = true;   // 0x1DC
        mbTrafficOn         = true;   // 0x1DD
        mbTrafficCheckingOn = true;   // 0x1DE
    }

    // @0x82481FC8
    void GuiEventNetworkCreateGame::SetFromGameParams(const GuiEventNetworkGameParams* lpParams)
    {
        // DWARF BrnGuiEventTypeDefs.h:6712..:6716, declared together ahead of the loop.
        u32 luRoundIndex;
        s32 liLandmarkIndex;
        s32 liNumLandmarks;
        BrnGameState::LandmarkIndex laLandmarks[BrnGameState::GameStateModuleIO::KI_MAX_LANDMARKS_IN_MODE];
        BrnTraffic::LightTriggerId lTriggerID;

        // Rebuild each of the ten Events from the parameters: gather that event's landmark
        // indices into laLandmarks (X360 loops GetNumLandmarks() halfwords through the
        // landmark accessor into the stack buffer), then Event::Construct(dest) with the
        // source event's id, trigger id, the gathered landmarks and the landmark count.
        for (luRoundIndex = 0; luRoundIndex < KI_NUM_EVENTS; ++luRoundIndex)
        {
            liNumLandmarks = lpParams->maEvents[luRoundIndex].GetNumLandmarks();
            for (liLandmarkIndex = 0; liLandmarkIndex < liNumLandmarks; ++liLandmarkIndex)
            {
                laLandmarks[liLandmarkIndex] = lpParams->maEvents[luRoundIndex].GetLandmark(liLandmarkIndex);
            }

            lTriggerID = lpParams->maEvents[luRoundIndex].GetTrafficLightTriggerId();
            maEvents[luRoundIndex].Construct(lpParams->maEvents[luRoundIndex].GetEventID(),
                                             lTriggerID,
                                             laLandmarks,
                                             liNumLandmarks);
        }

        // Copy the scalar option block verbatim (+0x1B8 .. +0x1DF), in the console's order.
        mbRanked            = lpParams->mbRanked;             // 0x1DF
        meGameMode          = lpParams->meGameMode;           // 0x1B8
        mePreviousGameMode  = lpParams->mePreviousGameMode;   // 0x1BC
        meSecurity          = lpParams->meSecurity;           // 0x1C0
        miNumRounds         = lpParams->miNumRounds;          // 0x1D0
        miVehicleClass      = lpParams->miVehicleClass;       // 0x1D4
        miNumRunnerCrashes  = lpParams->miNumRunnerCrashes;   // 0x1D8
        meBoostType         = lpParams->meBoostType;          // 0x1C4
        meVehicleChoice     = lpParams->meVehicleChoice;      // 0x1C8
        mbInfiniteBoost     = lpParams->mbInfiniteBoost;      // 0x1DC
        mbTrafficOn         = lpParams->mbTrafficOn;          // 0x1DD
        mbTrafficCheckingOn = lpParams->mbTrafficCheckingOn;  // 0x1DE
        miTimeLimit         = lpParams->miTimeLimit;          // 0x1CC
    }
}
