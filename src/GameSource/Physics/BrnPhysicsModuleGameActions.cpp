// BrnPhysics::PhysicsModule::HandleGameActions (@0x825A72F0): the pre-scene game-action dispatch of the physics module.
// DWARF home: BrnPhysicsModuleUpdateFunctions.cpp:1166 (x360 tree split).

#include "GameSource/Physics/BrnPhysicsModule.h"
#include "GameSource/Physics/BrnPhysicsModuleIO.h"                            // OutputBuffer::GetVehicleManagerOutputInterface (case 116)
#include "GameSource/Physics/VehicleManager/BrnVehicleManager.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/RaceCarPhysics.h"   // SetShowtimeAimDirection
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationInputInterface.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"                         // GameStateModuleIO::GameActionQueue
#include "GameSource/GameState/BrnGameActions.h"                               // PrepareForModeAction + GameModeParams::KU_FLAG_*
#include "GameShared/GameClasses/Core/CgsAssert.h"

namespace BrnPhysics
{
    void PhysicsModule::HandleGameActions(
        const BrnGameState::GameStateModuleIO::GameActionQueue* lpGameActionQueue,
        PhysicsModuleIO::OutputBuffer* lpPhysicsModuleOutputBuffer)
    {
        using namespace BrnGameState::GameStateModuleIO;

        const CgsModule::Event* lpAction;
        s32 liActionSize;
        s32 liActionType = lpGameActionQueue->GetFirstEvent(&lpAction, &liActionSize);

        while (lpAction != 0)
        {
            switch (liActionType)
            {
                case E_ACTION_IMPACT_TIME_START:
                {
                    const ImpactTimeStartAction* lpImpactTimeStart = static_cast<const ImpactTimeStartAction*>(lpAction);
                    mVehicleManager.StartImpactTime(lpImpactTimeStart->mfTimestepMultiplier, lpImpactTimeStart->mbDoForceAdditiveAftertouch);
                    break;
                }

                case E_ACTION_UPDATE_CAR_STATS:
                {
                    HandlePlayerStatsUpdate(static_cast<const SendCarStatsAction*>(lpAction));
                    break;
                }

                case E_ACTION_IMPACT_TIME_END:
                {
                    mVehicleManager.EndImpactTime();
                    break;
                }

                case E_ACTION_PREPARE_FOR_MODE:
                {
                    const PrepareForModeAction* lpPfmAction = static_cast<const PrepareForModeAction*>(lpAction);

                    if (lpPfmAction->IsFirstPrepareForMode())
                    {
                        const BrnGameState::GameModeParams* lpGameModeParams = lpPfmAction->GetGameModeParams();

                        mbIsOnlineGameMode = lpGameModeParams->mbIsOnline;

                        mVehicleManager.SetEasyCrashingEnabled(lpGameModeParams->GetFlag(BrnGameState::GameModeParams::KU_FLAG_ENABLE_EASY_CRASHING));

                        if (lpGameModeParams->GetFlag(BrnGameState::GameModeParams::KU_FLAG_USE_SHOWTIME_VEHICLE_BEHAVIOUR))
                        {
                            mVehicleManager.SetPlayerCarToShowtimeMode(true);
                        }

                        if (lpGameModeParams->GetFlag(BrnGameState::GameModeParams::KU_FLAG_PLAYER_MUST_BE_CRASHING))
                        {
                            mVehicleManager.SetPlayerCrashingNextUpdate();
                        }

                        if (lpGameModeParams->GetFlag(BrnGameState::GameModeParams::KU_FLAG_DONUT_START))
                        {
                            mVehicleManager.SwitchPlayerAIDonuttingAttribs(true);
                        }

                        mVehicleManager.TurnOffSlamsAndShunts();
                        mVehicleManager.OnGameModePrepare(lpGameModeParams->GetGameModeType());
                        mVehicleManager.SetTrafficCheckingAllowed(!lpGameModeParams->GetFlag(BrnGameState::GameModeParams::KU_FLAG_TRAFFIC_CHECKING_NOT_ALLOWED));
                        meCurrentGameMode = lpGameModeParams->GetGameModeType();
                    }
                    break;
                }

                case E_ACTION_START_PLAYING_MODE:
                {
                    mVehicleManager.TurnOnSlamsAndShunts();
                    mVehicleManager.TurnOnSlamsAndShuntsEffectsForRivals();
                    mVehicleManager.SwitchPlayerAIDonuttingAttribs(false);
                    break;
                }

                case E_ACTION_SHOW_MODE_RESULTS:
                case E_ACTION_STOP_MODE:
                {
                    const StopModeAction* lpStopModeAction = static_cast<const StopModeAction*>(lpAction);

                    mVehicleManager.SetEasyCrashingEnabled(false);
                    mVehicleManager.SetPlayerCarToShowtimeMode(false);
                    mbIsOnlineGameMode = false;
                    mVehicleManager.SetTrafficCheckingAllowed(true);
                    mVehicleManager.OnGameModeStop(lpStopModeAction->meGameModeType);
                    meCurrentGameMode = E_MODE_NONE;
                    break;
                }

                case E_ACTION_REMOTE_PLAYER_DISCONNECTED:
                {
                    mVehicleManager.ProcessNetworkCarDisconnect(static_cast<const RemotePlayerDisconnectedAction*>(lpAction));
                    break;
                }

                case E_ACTION_TRAFFIC_TYPE_REQUEST:
                {
                    const TrafficTypeRequestAction* lpRequestAction = static_cast<const TrafficTypeRequestAction*>(lpAction);
                    lpPhysicsModuleOutputBuffer->GetVehicleManagerOutputInterface()->GetTrafficTypeRequestQueue()->AddEvent(lpRequestAction->muTrafficVehicleIndex);
                    break;
                }

                case E_ACTION_SHOWTIME_INTRO_START:
                {
                    const ShowtimeIntroAction* lpIntroAction = static_cast<const ShowtimeIntroAction*>(lpAction);
                    Vehicle::RaceCarPhysics::SetShowtimeAimDirection(lpIntroAction->mAimDirection);
                    break;
                }

                case E_ACTION_TOGGLE_SHOWTIME_BEHAVIOUR:
                {
                    const ToggleShowtimeBehaviourAction* lpToggleAction = static_cast<const ToggleShowtimeBehaviourAction*>(lpAction);
                    mVehicleManager.SetShowtimeBehaviour(lpToggleAction->meShowtimeBehaviour);
                    break;
                }

                case E_ACTION_TAILGATING:
                {
                    const TailgatingAction* lpTailgatingAction = static_cast<const TailgatingAction*>(lpAction);
                    mVehicleManager.SetTailgatingVulnerability(lpTailgatingAction->meTailgatedCarIndex);
                    break;
                }

                case E_ACTION_CAR_SELECTION_CHANGED_DROPIN:
                {
                    mVehicleManager.SetStationaryPlayerWheelAngle(Vehicle::VehicleManager::E_STATIONARY_PLAYER_WHEEL_ANGLE_LEFT);
                    break;
                }

                case E_ACTION_SET_PLAYER_CAR_DRIVER:
                {
                    const SetPlayerCarDriverAction* lpPlayerDriverAction = static_cast<const SetPlayerCarDriverAction*>(lpAction);

                    if (lpPlayerDriverAction->meCarControl != BrnWorld::E_CAR_CONTROL_NONE)
                    {
                        mVehicleManager.SetStationaryPlayerWheelAngle(Vehicle::VehicleManager::E_STATIONARY_PLAYER_WHEEL_ANGLE_STRAIGHT);
                    }
                    break;
                }

                case E_ACTION_PAINT_SHOP_DRIVE_THRU:
                {
                    mDeformationInput.ResetPlayerScratches();
                    break;
                }

                default:
                    break;
            }

            liActionType = lpGameActionQueue->GetNextEvent(lpAction, &lpAction, &liActionSize);
        }
    }
}
