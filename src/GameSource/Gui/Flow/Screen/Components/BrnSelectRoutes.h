#pragma once
// ===================================================================================
// BrnGui::SelectRoutes  -- owning header
//   b5-decomp/src/GameSource/Gui/Flow/Screen/Components/BrnSelectRoutes.h
//
// The route-selection component BrnGui::OnlineSelectRoute embeds: per round, the start
// point, the checkpoints and the finish point picked for the online race, shown as a
// scrolling menu with an up and a down arrow.
//
// Class shape and member order are the debug-info's (BrnSelectRoutes.h:46), checked
// against the console: OnlineSelectRoute's constructor builds this component's vtable, the
// menu at +0x730 and the two arrow animators at +0x17F0 / +0x187C; the getters below read
// the menu highlight at +0x7D5, miCurrentRound at +0x190C, miStartItem at +0x1910,
// maiNumCheckpoints at +0x1914 and the landmark lane at +0x8C + 100 * checkpoint +
// 2 * round. Members are reached by name; the console offsets are documentary.
// ===================================================================================
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiComponent.h"         // CgsGui::GuiComponent (base)
#include "GameSource/GameState/BrnGameStateTypes.h"                         // BrnGameState::LandmarkIndex
#include "GameSource/Gui/Flow/Shared/Components/BrnAnimationComponent.h"    // BrnGui::AnimationComponent
#include "GameSource/Gui/Flow/Shared/Components/BrnMenuComponent.h"         // BrnGui::MenuComponent
#include "SharedClasses/World/BrnWorldRegion.h"                             // BrnWorld::ECounty
#include "SharedClasses/Traffic/BrnTrafficLightTrigger.h"                   // BrnTraffic::LightTriggerId (CheckpointData::maStartLightTriggerID)
#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT_AT (header-inline SetCurrentRound)
#include "GameSource/Gui/BrnGuiCache.h"                                     // GuiCache (header-inline SetCurrentlySelectedCheckpointLandmark)
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                             // GuiEventUpdateSatNav::SatNavIconInfo
#define CGS_ARTIST_BRNSELECTROUTES_H_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnSelectRoutes.h"

namespace CgsModule { struct Event; }

namespace BrnGui
{
    class GuiCache;
    struct GuiEventNetworkGameParams;

    struct SelectRoutes : public CgsGui::GuiComponent
    {
        // debug-info BrnSelectRoutes.h:54.
        enum EChangedItem
        {
            E_CHANGED_ITEM_LANDMARK            = 0,
            E_CHANGED_ITEM_CHECKPOINT          = 1,
            E_CHANGED_ITEM_EDIT_CHECKPOINT     = 2,
            E_CHANGED_ITEM_EDIT_NEW_CHECKPOINT = 3,
            E_CHANGED_ITEM_FINISHED_EDIT       = 4,
            E_CHANGED_ITEM_COUNT               = 5,
        };

        // debug-info BrnSelectRoutes.h:65.
        enum EMenuItemType
        {
            E_MENU_ITEM_TYPE_START_POINT    = 0,
            E_MENU_ITEM_TYPE_CHECKPOINT     = 1,
            E_MENU_ITEM_TYPE_ADD_CHECKPOINT = 2,
            E_MENU_ITEM_TYPE_FINISH_POINT   = 3,
            E_MENU_ITEM_TYPE_DONE           = 4,
            E_MENU_ITEM_TYPE_COUNT          = 5,
        };

        // debug-info BrnSelectRoutes.h:50 (GetCheckpointLandmark's bound).
        static const s32 KI_MAX_CHECKPOINTS = 17;
        // debug-info BrnSelectRoutes.h:51/:52, defined cpp:38/:39 (ARTIST .rdata 0x8204CA50 = 1000.0f,
        // 0x8204CA54 = 200.0f). Public: OnlineSelectRoute reads both from their symbols
        // (DisplayTooShortRouteMessage 0x8249EFB4, UpdateAfterToggleChange 0x8249E558).
        static const f32 KF_MIN_ROUTE_DISTANCE;
        static const f32 KF_MIN_CHECKPOINT_DISTANCE;
        // The per-round array length of CheckpointData and maiNumCheckpoints (debug-info [10]).
        static const s32 KI_MAX_ROUNDS = 10;

        // debug-info BrnSelectRoutes.h:193 -- one checkpoint slot across every round (100 bytes).
        struct CheckpointData
        {
            BrnGameState::LandmarkIndex maLandmarkIndex[KI_MAX_ROUNDS];   // +0x00
            BrnTraffic::LightTriggerId  maStartLightTriggerID[KI_MAX_ROUNDS];   // +0x14
            BrnWorld::ECounty           maeSelectedCounty[KI_MAX_ROUNDS];       // +0x3C
        };

        virtual void Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                               const char* lpacParentName) ;
        void Setup(const GuiEventNetworkGameParams* lpGameParams, GuiCache* lpGuiCache);
        void Update();
        void AppendExpectedAptComponent(GuiFlow leFlow, GuiCache* lpGuiCache);
        void Show();
        void Hide();
        void SetupMenuText();
        void HighlightAddCheckpoint();

        // PC state-queue boundary: ARTIST reads the header-stripped 8-byte
        // {padId, buttonId} record. DWARF spells GuiEventControllerInputPressed*;
        // the canonical PC event also contains its explicit 12-byte queue header.
        EChangedItem HandleControllerInput(const CgsGui::GuiEventControllerInputPressed* lpControllerEvent);

        s32 GetNumberCheckpoints(s32 liRoundNumber) const;
        BrnTraffic::LightTriggerId GetStartLightTriggerID(s32 liRoundNumber) const;
        u32 GetStartPointEventIndex(s32 liRoundNumber) const;
        void SetCurrentRound(s32 liRoundNumber);
        s32 GetCurrentRound() const;
        EMenuItemType GetCurrentMenuItemType() const;
        void SetStartLightTriggerID(s32 liRoundNumber, BrnTraffic::LightTriggerId lStartLightTriggerID);
        void SetCurrentlySelectedCheckpointLandmark(s32 liRoundNumber,
                                                    BrnGameState::LandmarkIndex lLandmarkIndex);
        void RemoveLastCheckpoint();

        // absolute menu-item index of the highlighted row, or 0 when no row
        // is highlighted.
        s32 GetCurrentlySelectedCheckpointIndex() const;

        // the landmark stored for (round, checkpoint).
        BrnGameState::LandmarkIndex GetCheckpointLandmark(s32 liRoundNumber,
                                                          s32 liCheckpointIndex) const;

        // the landmark for the checkpoint the highlighted row stands for.
        BrnGameState::LandmarkIndex GetCurrentlySelectedCheckpointLandmark(s32 liRoundNumber) const;

        // classify an absolute menu row for the current round.
        EMenuItemType GetMenuItemType(s32 liItemIndex) const;

        // Copy a preset event's route (start trigger, checkpoints, counties) into the current
        // round. Body in the .cpp.
        void SetRouteFromPresetEvent(s32 liPresetEventID);

    private:
        // debug-info BrnSelectRoutes.h:200, defined cpp:36 = 6 (ARTIST .rdata 0x8204CA4C).
        static const s32 KI_NUM_DISPLAYABLE_CHECKPOINTS;
        // DWARF BrnSelectRoutes.cpp:48, a private static array of (non-const) pointers: ARTIST keeps it in
        // .data at 0x82F25298 = {"invisible", "visible", "animate"} and loads an entry per use (Hide 0x82418D18).
        static const char KAC_ADD_ROUND_STRING_ID[30];            // DWARF class statics (defined in the .cpp)
        static const char KAC_DONE_STRING_ID[24];
        static const char KAC_ROUND_STRING_FORMAT_ID[35];
        static const char KAC_ROUND_STRING_ID[35];
        static const char KAC_START_POINT_TITLE_STRING_ID[33];
        static const char KAC_FINISH_POINT_TITLE_STRING_ID[34];
        static const char* KPC_ARROW_ANIMATION_STATES[3];
        bool SelectRandomLandmark(s32 liCheckpointItem, BrnWorld::ECounty leCounty);

        // Pick a random online landmark (checkpoint) / finish point for the given checkpoint row
        // of liRoundNumber, in leCounty (E_COUNTY_COUNT == anywhere), and return its landmark;
        // -1 when nothing qualifies. Bodies in the .cpp.
        BrnGameState::LandmarkIndex GenerateRandomLandmark(s32 liRoundNumber, s32 liCheckpointItem,
                                                           BrnWorld::ECounty leCounty);
        BrnGameState::LandmarkIndex GenerateRandomFinishPoint(s32 liRoundNumber, s32 liCheckpointItem,
                                                              BrnWorld::ECounty leCounty);
        // Pick a random event start in leCounty far enough from the first checkpoint and return
        // its traffic-light trigger id (the LightTriggerId handle); -1 when nothing qualifies.
        BrnTraffic::LightTriggerId GenerateRandomStartPoint(s32 liRoundNumber, BrnWorld::ECounty leCounty);

        // ---- data members (debug-info order; console offsets documentary) --------------------
        CheckpointData     maCheckpointData[KI_MAX_CHECKPOINTS];   // +0x008C
        MenuComponent      mMenuOptions;                           // +0x0730
        AnimationComponent mUpArrowAnimator;                       // +0x17F0
        AnimationComponent mDownArrowAnimator;                     // +0x187C
        GuiCache*          mpGuiCache;                             // +0x1908
        s32                miCurrentRound;                         // +0x190C
        s32                miStartItem;                            // +0x1910
        s32                maiNumCheckpoints[KI_MAX_ROUNDS];       // +0x1914
    };

    // Header-inline accessors: DWARF places their definitions in BrnSelectRoutes.h (lines
    // cited per function) and ARTIST has no out-of-line copy of any of them; SetCurrentRound's
    // asserts name the header (OnlineSelectRoute::SelectRound 0x82493610 / 0x82493634).

    // DWARF h:277.
    inline s32 SelectRoutes::GetNumberCheckpoints(s32 liRoundNumber) const
    {
        return maiNumCheckpoints[liRoundNumber];
    }

    // DWARF h:320.
    inline BrnTraffic::LightTriggerId SelectRoutes::GetStartLightTriggerID(s32 liRoundNumber) const
    {
        return maCheckpointData[0].maStartLightTriggerID[liRoundNumber];
    }

    // DWARF h:338.
    inline void SelectRoutes::SetCurrentRound(s32 liRoundNumber)
    {
        CGS_ASSERT_AT(liRoundNumber >= 0, "liRound >= 0", CGS_ARTIST_BRNSELECTROUTES_H_FILE, 340);
        CGS_ASSERT_AT(static_cast<u32>(liRoundNumber) < KI_MAX_ROUNDS,
                      "((uint32_t)liRound) < BrnGameState::GameStateModuleIO::KU_MAX_ONLINE_ROUNDS_IN_MODE",
                      CGS_ARTIST_BRNSELECTROUTES_H_FILE, 341);
        miCurrentRound = liRoundNumber;
    }

    // DWARF h:347.
    inline s32 SelectRoutes::GetCurrentRound() const
    {
        return miCurrentRound;
    }

    // DWARF h:209, header-inline: listed without a line in the BrnGuiComponentUnity and
    // BrnGuiOnlineScreenUnity CUs; ARTIST inlines it into OnlineSelectRoute::UpdateIconManager
    // (0x824A95FC..0x824A9618) and keeps the COMDAT 0x82418B90 for HandleControllerInput.
    // Absolute menu index = first-checkpoint item + highlighted row; 0 when unselected.
    inline s32 SelectRoutes::GetCurrentlySelectedCheckpointIndex() const
    {
        if (mMenuOptions.GetHighlightedIndex() == -1)
            return 0;

        return miStartItem + mMenuOptions.GetHighlightedIndex();
    }

    // GetCurrentlySelectedCheckpointIndex (ARTIST COMDAT 0x82418B90) is header-inline in BrnSelectRoutes.h.

    // ---- GetCheckpointLandmark @ 0x824837B8 ---------------------------------------
    inline BrnGameState::LandmarkIndex SelectRoutes::GetCheckpointLandmark(s32 liRoundNumber,
                                                                    s32 liCheckpointIndex) const
    {
        CGS_ASSERT_AT(liCheckpointIndex > 0,
            "liCheckpointIndex > 0", CGS_ARTIST_BRNSELECTROUTES_H_FILE, 288 /* ARTIST 0x824837EC */);
        CGS_ASSERT_AT(liCheckpointIndex < KI_MAX_CHECKPOINTS,
            "liCheckpointIndex < KI_MAX_CHECKPOINTS",
                CGS_ARTIST_BRNSELECTROUTES_H_FILE, 289 /* ARTIST 0x82483810 */);

        CGS_ASSERT_AT(liCheckpointIndex < maiNumCheckpoints[liRoundNumber],
            "liCheckpointIndex < maiNumCheckpoints[ liRoundNumber ]",
                CGS_ARTIST_BRNSELECTROUTES_H_FILE, 290 /* ARTIST 0x82483840 */);


        return maCheckpointData[liCheckpointIndex].maLandmarkIndex[liRoundNumber];
    }

    // ---- GetCurrentlySelectedCheckpointLandmark @ 0x824899E8 ----------------------
    // A checkpoint row reports its own checkpoint. The finish-point row reports the current
    // checkpoint when the round is full, otherwise the previous one; any other row has none.
    inline BrnGameState::LandmarkIndex
    SelectRoutes::GetCurrentlySelectedCheckpointLandmark(s32 liRoundNumber) const
    {
        if (GetMenuItemType(GetCurrentlySelectedCheckpointIndex()) == E_MENU_ITEM_TYPE_CHECKPOINT)
        {
            return GetCheckpointLandmark(liRoundNumber, GetCurrentlySelectedCheckpointIndex());
        }
        else if (GetMenuItemType(GetCurrentlySelectedCheckpointIndex()) == E_MENU_ITEM_TYPE_FINISH_POINT)
        {
            if (maiNumCheckpoints[miCurrentRound] < KI_MAX_CHECKPOINTS)
            {
                return GetCheckpointLandmark(liRoundNumber, GetCurrentlySelectedCheckpointIndex() - 1);
            }
            else
            {
                return GetCheckpointLandmark(liRoundNumber, GetCurrentlySelectedCheckpointIndex());
            }
        }

        return BrnGameState::LandmarkIndex(0);
    }

    // DWARF h:438.
    inline SelectRoutes::EMenuItemType SelectRoutes::GetCurrentMenuItemType() const
    {
        return GetMenuItemType(GetCurrentlySelectedCheckpointIndex());
    }

    // DWARF h:410 (liCheckpointIndex). ARTIST 0x82483920: despite its name this shifts every checkpoint after the
    // current selected row down one slot, the three per-round fields (county, start trigger, landmark) in that order,
    // for the current round and, in road rage, the next one; the tail call is SetupMenuText.
    inline void SelectRoutes::RemoveLastCheckpoint()
    {
        s32 liCheckpointIndex;
        for (liCheckpointIndex = GetCurrentlySelectedCheckpointIndex();
             liCheckpointIndex < maiNumCheckpoints[miCurrentRound] - 1; ++liCheckpointIndex)
        {
            maCheckpointData[liCheckpointIndex].maeSelectedCounty[miCurrentRound] =
                maCheckpointData[liCheckpointIndex + 1].maeSelectedCounty[miCurrentRound];
            maCheckpointData[liCheckpointIndex].maStartLightTriggerID[miCurrentRound] =
                maCheckpointData[liCheckpointIndex + 1].maStartLightTriggerID[miCurrentRound];
            maCheckpointData[liCheckpointIndex].maLandmarkIndex[miCurrentRound] =
                maCheckpointData[liCheckpointIndex + 1].maLandmarkIndex[miCurrentRound];
            if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
            {
                maCheckpointData[liCheckpointIndex].maeSelectedCounty[miCurrentRound + 1] =
                    maCheckpointData[liCheckpointIndex + 1].maeSelectedCounty[miCurrentRound + 1];
                maCheckpointData[liCheckpointIndex].maStartLightTriggerID[miCurrentRound + 1] =
                    maCheckpointData[liCheckpointIndex + 1].maStartLightTriggerID[miCurrentRound + 1];
                maCheckpointData[liCheckpointIndex].maLandmarkIndex[miCurrentRound + 1] =
                    maCheckpointData[liCheckpointIndex + 1].maLandmarkIndex[miCurrentRound + 1];
            }
        }
        --maiNumCheckpoints[miCurrentRound];
        if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
        {
            --maiNumCheckpoints[miCurrentRound + 1];
        }
        SetupMenuText();
    }

    // DWARF h:378 (liOffset) / :379 (lIconInfo). ARTIST 0x82489B18 (a short route's finish menu row edits the
    // preceding stored slot): the menu row is re-derived at every use (GetMenuItemType's argument is expanded five
    // times, no local holds it) and liOffset is zeroed before the landmark lookup (`li r29, 0` @0x82489B3C).
    inline void SelectRoutes::SetCurrentlySelectedCheckpointLandmark(s32 liRoundNumber,
                                                                     BrnGameState::LandmarkIndex lLandmarkIndex)
    {
        s32 liOffset = 0;
        GuiEventUpdateSatNav::SatNavIconInfo lIconInfo;
        mpGuiCache->GetLandmarkInfoFromIndex(lLandmarkIndex, &lIconInfo);
        if (GetMenuItemType(GetCurrentlySelectedCheckpointIndex()) == E_MENU_ITEM_TYPE_DONE ||
            GetMenuItemType(GetCurrentlySelectedCheckpointIndex()) == E_MENU_ITEM_TYPE_ADD_CHECKPOINT)
        {
            CGS_FAIL_AT("Checkpoint not selected!\n", CGS_ARTIST_BRNSELECTROUTES_H_FILE, 385);
        }
        else
        {
            if (GetMenuItemType(GetCurrentlySelectedCheckpointIndex()) == E_MENU_ITEM_TYPE_FINISH_POINT &&
                maiNumCheckpoints[miCurrentRound] < KI_MAX_CHECKPOINTS)
            {
                liOffset = 1;
            }
            maCheckpointData[GetCurrentlySelectedCheckpointIndex() - liOffset].maeSelectedCounty[liRoundNumber] = lIconInfo.GetCounty();
            maCheckpointData[GetCurrentlySelectedCheckpointIndex() - liOffset].maLandmarkIndex[liRoundNumber] = lLandmarkIndex;
            if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
            {
                maCheckpointData[GetCurrentlySelectedCheckpointIndex() - liOffset].maeSelectedCounty[liRoundNumber + 1] = lIconInfo.GetCounty();
                maCheckpointData[GetCurrentlySelectedCheckpointIndex() - liOffset].maLandmarkIndex[liRoundNumber + 1] = lLandmarkIndex;
            }
        }
    }
}


namespace BrnGui {
    // ARTIST 82483878; round is the argument, not miCurrentRound.
    inline void SelectRoutes::SetStartLightTriggerID(s32 liRoundNumber, BrnTraffic::LightTriggerId lStartLightTriggerID)
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpStart = mpGuiCache->GetEventStartInfoFromLightTriggerID(lStartLightTriggerID);
        CGS_ASSERT_AT(lpStart,
            "lpEventStart",
                "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnSelectRoutes.h", 360 /* ARTIST 0x824838B0 */);

        maCheckpointData[0].maeSelectedCounty[liRoundNumber] = static_cast<BrnWorld::ECounty>(lpStart->GetCounty());
        maCheckpointData[0].maStartLightTriggerID[liRoundNumber] = lStartLightTriggerID;
        if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
        {
            maCheckpointData[0].maeSelectedCounty[liRoundNumber + 1] = static_cast<BrnWorld::ECounty>(lpStart->GetCounty());
            maCheckpointData[0].maStartLightTriggerID[liRoundNumber + 1] = lStartLightTriggerID;
        }
    }
}
