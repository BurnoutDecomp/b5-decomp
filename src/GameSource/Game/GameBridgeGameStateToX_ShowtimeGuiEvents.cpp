// BrnGameModule::TranslateShowtimeActionToGuiEvent, one member of DWARF's GameSource/Game/GameBridgeGameStateToX.cpp
// (ARTIST's asserts name that file); kept in its own file in this tree.
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameSource/Game/GameBridgeGameStateToX.h"                // PushGuiEvent<T>
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/GameBridgeGameStateToX.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                    // GuiHUDMessageSignSmashed / CrushCombo / ShowtimeMultiplier / ShowtimeModeSwitch
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"              // GuiHitVehicleEvent / GuiLeaptVehicleEvent / GuiShowtimeScoreUpdate / GuiShowtimeJustBounced
#include "GameSource/GameState/BrnGameActions.h"                   // the six showtime action payload homes
#include "GameSource/GameState/BrnGameStateModule.h"               // GameStateModule::GetModeManager()
#include "GameSource/GameState/ModeManager/BrnModeManager.h"       // ModeManager::GetScoringSystem()
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"  // ScoringSystem::GetCrashScorer()
#include "GameSource/GameState/ModeManager/Scoring/BrnCrashModeScoringRecentCrash.h" // CrashModeScoring::DealWithShowtimeStunt
#include "GameShared/GameClasses/Gui/CgsGuiModuleIO.h"             // InputBuffer::GetGuiEvents()

namespace BrnGame
{
// ARTIST 0x823E1988 (DWARF GameBridgeGameStateToX.cpp:3764): translate one showtime action (127..144) into its GUI event.
void BrnGameModule::TranslateShowtimeActionToGuiEvent(
        s32 liActionId,
        const CgsModule::Event* lpAction,
        CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput)
{
    using namespace BrnGameState::GameStateModuleIO;

    switch (liActionId)
    {
        case E_ACTION_WORLD_STUNT_PERFORMED:
        {
            const WorldStuntAction* lpStuntAction = reinterpret_cast<const WorldStuntAction*>(lpAction);
            mGameStateModule.GetModeManager()->GetScoringSystem()->GetCrashScorer()->DealWithShowtimeStunt(lpStuntAction);
            break;
        }

        case E_ACTION_SHOWTIME_UPDATE:
        {
            const ShowtimeUpdateAction* lpShowtimeUpdateAction = reinterpret_cast<const ShowtimeUpdateAction*>(lpAction);
            CGS_ASSERT_AT(lpShowtimeUpdateAction != 0, "lpShowtimeUpdateAction", CGS_ARTIST_FILE, 3976);
            BrnGui::GuiShowtimeScoreUpdate lShowtimeScoreUpdate;
            lShowtimeScoreUpdate.mNetworkPlayerID = lpShowtimeUpdateAction->mNetworkPlayerID;
            lShowtimeScoreUpdate.meActiveRaceCarIndex = lpShowtimeUpdateAction->meActiveRaceCarIndex;
            lShowtimeScoreUpdate.miShowtimeScore = lpShowtimeUpdateAction->miShowtimeScore;
            mGuiModule.AddGuiEvent(lShowtimeScoreUpdate, lpGuiInput);
            break;
        }

        case E_ACTION_SHOWTIME_MODE_SWITCH:
        {
            const ShowtimeModeSwitchAction* lpShowtimeModeSwitchAction = reinterpret_cast<const ShowtimeModeSwitchAction*>(lpAction);
            CGS_ASSERT_AT(lpShowtimeModeSwitchAction != 0, "lpShowtimeModeSwitchAction", CGS_ARTIST_FILE, 3992);
            BrnGui::GuiShowtimeModeSwitch lShowtimeModeSwitch;
            lShowtimeModeSwitch.mNetworkPlayerID = static_cast<s32>(lpShowtimeModeSwitchAction->mNetworkPlayerID);
            lShowtimeModeSwitch.meActiveRaceCarIndex = lpShowtimeModeSwitchAction->meActiveRaceCarIndex;
            lShowtimeModeSwitch.miFinalShowtimeScore = lpShowtimeModeSwitchAction->miFinalShowtimeScore;
            lShowtimeModeSwitch.mbEnteringShowtime = lpShowtimeModeSwitchAction->mbEnteringShowtime;
            mGuiModule.AddGuiEvent(lShowtimeModeSwitch, lpGuiInput);
            break;
        }

        case E_ACTION_VEHICLE_LEAPT:
        {
            BrnGui::GuiLeaptVehicleEvent lLeaptEvent;
            mGuiModule.AddGuiEvent(lLeaptEvent, lpGuiInput);
            break;
        }

        case E_ACTION_VEHICLE_HIT:
        {
            const VehicleHitAction* lpHitAction = reinterpret_cast<const VehicleHitAction*>(lpAction);
            BrnGui::GuiHitVehicleEvent lGuiEvent;
            lGuiEvent.muVehicleIndex = lpHitAction->muTrafficEntityIndex;
            lGuiEvent.meVehicleClass = lpHitAction->meVehicleClass;
            lGuiEvent.miVehicleClassTotalHit = lpHitAction->miVehicleTypeCrashed;
            lGuiEvent.miVehicleBaseScore = lpHitAction->miVehicleBaseScore;
            lGuiEvent.meVehicleScoreCategory = lpHitAction->meVehicleScoreCategory;
            lGuiEvent.miVehicleChainBonus = lpHitAction->miComboBonusEarned;
            mGuiModule.AddGuiEvent(lGuiEvent, lpGuiInput);

            // Every tenth car crashed.
            if ((lpHitAction->miTotalVehiclesCrashed % 10) == 0)
            {
                BrnGui::GuiHUDMessageCrushCombo lHUDMessage;
                lHUDMessage.miCrushComboCount = lpHitAction->miTotalVehiclesCrashed;
                mGuiModule.AddGuiEvent(lHUDMessage, lpGuiInput);
            }

            if (lpHitAction->miScoreMultiplierEarned > 0)
            {
                BrnGui::GuiHUDMessageShowtimeMultiplier lHUDMessage;
                lHUDMessage.miMultiplierEarned = lpHitAction->miScoreMultiplierEarned;
                lHUDMessage.miNewMultiplier = lpHitAction->miTotalScoreMultiplier;
                mGuiModule.AddGuiEvent(lHUDMessage, lpGuiInput);
            }
            break;
        }

        case E_ACTION_ENTER_NEW_ROAD:
            break;

        case E_ACTION_JUST_BOUNCED:
        {
            const JustBouncedAction* lpBouncedAction = reinterpret_cast<const JustBouncedAction*>(lpAction);
            BrnGui::GuiShowtimeJustBounced lGuiBouncedEvent;
            lGuiBouncedEvent.mbOnCar = lpBouncedAction->mbOnCar;
            lGuiBouncedEvent.mbBoostedBounce = lpBouncedAction->mbBoostedBounce;
            mGuiModule.AddGuiEvent(lGuiBouncedEvent, lpGuiInput);
            break;
        }

        case E_ACTION_OVERHEAD_SIGN_HIT:
        {
            const OverheadSignHitAction* lpHitSignAction = reinterpret_cast<const OverheadSignHitAction*>(lpAction);
            BrnGui::GuiHUDMessageSignSmashed lHUDMessage;
            lHUDMessage.miPointsAwarded = lpHitSignAction->miPointsAwarded;
            mGuiModule.AddGuiEvent(lHUDMessage, lpGuiInput);
            break;
        }

        default:
            CGS_FAIL_AT("Unknown Showtime action.", CGS_ARTIST_FILE, 4075);
            break;
    }
}

} // namespace BrnGame

#undef CGS_ARTIST_FILE
