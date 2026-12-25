// GameStateModule::ProcessGameEvents, one member of DWARF's GameSource/GameState/BrnGameStateModule.cpp (ARTIST's asserts
// name that file); kept in its own file in this tree.
#include "GameSource/GameState/BrnGameStateModule.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameSource/GameState/BrnGameActions.h"
#include "GameSource/GameState/BrnGameEvents.h"
#include "GameSource/GameState/BrnGameStateModuleIO.h"
#include "GameSource/GameState/Progression/BrnProfile.h"
#include "GameSource/GameState/Progression/BrnProgressionManager.h"
#include "GameShared/GameClasses/Containers/CgsArray.h"
#include "GameShared/GameClasses/Containers/CgsBitArray.h"
#include "GameShared/GameClasses/Core/CgsID.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameSource/GameState/SharedIO/BrnGameActionData.h"
#include "GameSource/GameState/CarSelect/BrnCarSelectManager.h"
#include "GameSource/GameState/CarSelect/BrnOnlineCarSelectManager.h"
#include "GameSource/GameState/ModeManager/BrnModeManager.h"
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"
#include "GameSource/GameState/Progression/BrnProgressionCarData.h"
#include "GameSource/GameState/Progression/BrnProgressionLiveryData.h"
#include "GameSource/GameState/Progression/BrnDerivedCars.h"
#include "SharedClasses/DataLists/VehicleList.h"
#include "SharedClasses/DataLists/VehicleListEntry.h"
#include <cstring>
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h"
#include "GameShared/GameClasses/System/Timer/CgsFrameRate.h"
#include "GameSource/GameState/NetworkRoundManager/BrnNetworkRoundManager.h"
#include "GameSource/GameState/FlybyManager/BrnGameStateOnlineFlybyManager.h"
#include "GameSource/GameState/RichPresenceManager/X360/BrnGameStateRichPresenceManagerX360.h"
#include "GameSource/GameState/TrainingManager/BrnTrainingManager.h"
#include "GameSource/GameState/TakedownManager/BrnTakedownManager.h"
#include "GameSource/GameState/MugshotManager/BrnMugshotManager.h"
#include "GameSource/GameState/PaybackManager/BrnPaybackManager.h"
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h"
#include "GameSource/GameState/RoadRules/BrnRoadRulesManager.h"
#include "GameSource/GameState/StreetData/BrnGameStateStreetManager.h"
#include "SharedClasses/Progression/BrnTrainingTypes.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"
#include "GameSource/GameState/ModeManager/GameModes/BrnGameMode.h"
#include "GameSource/GameState/ModeManager/Scoring/BrnCrashModeScoringRecentCrash.h"
#include "GameSource/GameState/RumbleManager/BrnRumbleManager.h"
#include "GameSource/GameState/Offences/BrnStuntManager.h"
#include "GameSource/GameState/DeveloperChallengeManager/BrnDeveloperChallengeManager.h"
#include "GameSource/GameState/AchievementManager/BrnGameStateAchievementManagerBase.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"
#include "GameShared/GameClasses/World/CgsWorldMap2D.h"
#include "GameSource/GameState/BrnCgsPlayerName.h"
#include "GameSource/GameState/SharedIO/BrnTargetEventScore.h"
#include "GameSource/GameState/Progression/BrnProgressionRivalData.h"
#include "GameSource/GameState/ModeManager/ChallengeManager/BrnChallengeManager.h"
#include "GameSource/GameState/ImageManager/BrnGameStateImageManagerBase.h"
#include "GameSource/World/AI/Route/BrnRouteMapModuleIO.h"
#include "SharedClasses/Progression/BrnProgressionData.h"
#include "SharedClasses/Progression/BrnRival.h"
#include "SharedClasses/Progression/BrnRace.h"
#include "SharedClasses/World/BrnWorldRegion.h"
#include "GameSource/BurnoutConstants.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"
#include "GameSource/GameState/InviteManager/BrnGameStateInviteManager.h"
#include "rw/math/fpu/trig.h"

#ifndef CGS_ARTIST_FILE
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/BrnGameStateModule.cpp"
#endif

namespace BrnGameState
{

// ARTIST 0x823A0A18 (DWARF BrnGameStateModule.cpp:1716). The cases stand in source order: ARTIST's assert lines and the
// PS3 line table agree on it. The ids follow the X360 enum (BrnGameEvents.h).
void GameStateModule::ProcessGameEvents(const GameStateModuleIO::GameEventQueue* lpEventQueue,
                                        GameStateModuleIO::GameActionQueue* lpOutputActionQueue,
                                        const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                                        GameStateModuleIO::OutputBuffer* lpOutput)
{
    using namespace GameStateModuleIO;

    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventType;

    CgsDev::PerfMonCpu::StartMonitor(miProcessEventsPM);

    mTimerStatusInterface = *lpInput->GetTimerStatusInterface();

    liEventType = lpEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
    while (lpEvent != 0)
    {
        switch (liEventType)
        {
        case E_EVENT_RACE_CAR_NEEDS_HIDING:
            mModeManager.GetCurrentGameMode()->HandleGameEvents(lpEvent, E_EVENT_RACE_CAR_NEEDS_HIDING);
            break;

        case E_EVENT_PLAYER_IN_SHORT_CUT:
            mModeManager.GetCurrentGameMode()->OnPlayerInShortCut();
            break;

        case E_EVENT_SETUP_PLAYER_CAR:
        {
            const SetupPlayerCarEvent* lpSetupPlayerCarEvent = reinterpret_cast<const SetupPlayerCarEvent*>(lpEvent);
            ResetPlayerCarAction lResetPlayerCarAction;

            CGS_ASSERT_AT(!mCarSelectManager.IsInJunkyard(), "!mCarSelectManager.IsInJunkyard()", CGS_ARTIST_FILE, 1839);

            OnPlayerCarChange(lpSetupPlayerCarEvent->mCarModelId, lpSetupPlayerCarEvent->mWheelModelId,
                              lpOutputActionQueue, true);

            lResetPlayerCarAction.Construct();
            lResetPlayerCarAction.SetPlayerScoringIndex(
                mModeManager.GetScoringSystem()->GetPlayerScoringIndex(GetPlayerActiveRaceCarIndex()));
            lResetPlayerCarAction.SetLocation(lpSetupPlayerCarEvent->mPosition, lpSetupPlayerCarEvent->mDirection);
            lResetPlayerCarAction.SetCarData(lpSetupPlayerCarEvent->mCarModelId, lpSetupPlayerCarEvent->mWheelModelId);

            f32 lfBaseDeformationAmount =
                mProgressionManager.GetProfile()->GetPlayerBaseDeformAmount(lpSetupPlayerCarEvent->mCarModelId);
            lResetPlayerCarAction.SetDeformAmount(lfBaseDeformationAmount);
            if (lfBaseDeformationAmount > 0.0f)
            {
                lResetPlayerCarAction.SetDeformationResetType(1);
            }
            else
            {
                lResetPlayerCarAction.SetDeformationResetType(-1);
            }
            lpOutputActionQueue->AddGameAction(lResetPlayerCarAction);
            break;
        }

        case E_EVENT_REQUEST_CAR_UNLOCK_EVENT:
        {
            const RequestCarUnlockEvent* lpRequestCarUnlockEvent =
                reinterpret_cast<const RequestCarUnlockEvent*>(lpEvent);
            CGS_ASSERT_AT(lpRequestCarUnlockEvent != NULL, "lpRequestCarUnlockEvent != NULL", CGS_ARTIST_FILE, 1874);
            mProgressionManager.AddCar(lpRequestCarUnlockEvent->mCarModelId,
                                       BrnProgression::CarData::E_UNLOCK_TYPE_SPONSOR);
            break;
        }

        case E_EVENT_TELEPORT_PLAYER_CAR:
        {
            const TeleportPlayerCarEvent* lpTeleportPlayerCarEvent = reinterpret_cast<const TeleportPlayerCarEvent*>(lpEvent);
            ResetPlayerCarAction lResetPlayerCarAction;

            // Same car, new pose: no scoring slot and no deformation; the reset type (+0x38) is not written.
            lResetPlayerCarAction.Construct();
            lResetPlayerCarAction.SetLocation(lpTeleportPlayerCarEvent->mPosition, lpTeleportPlayerCarEvent->mDirection);
            lResetPlayerCarAction.SetCarData(mCurrentCarId, mCurrentWheelId);
            lpOutputActionQueue->AddGameAction(lResetPlayerCarAction);
            break;
        }

        case E_EVENT_CHANGE_PLAYER_CAR:
            if (mCarSelectManager.IsInJunkyard())
            {
                mCarSelectManager.ForceExitJunkyard(lpOutputActionQueue, false);
            }
            HandleChangePlayerCarEvent(reinterpret_cast<const ChangePlayerCarEvent*>(lpEvent),
                                       lpOutputActionQueue);
            break;

        case E_EVENT_SELECT_PLAYER_CAR:
        {
            const SelectPlayerCarEvent* lpSelectPlayerCarEvent =
                reinterpret_cast<const SelectPlayerCarEvent*>(lpEvent);
            if (mCarSelectManager.IsInJunkyard())
            {
                mCarSelectManager.RequestChangeCar(lpSelectPlayerCarEvent->mCarModelId);
            }
            else if (mOnlineCarSelectManager.IsInOnlineCarSelect())
            {
                mOnlineCarSelectManager.RequestChangeCar(lpOutputActionQueue, lpSelectPlayerCarEvent->mCarModelId);
            }
            else
            {
                CGS_FAIL_AT("Should be either in the junkyard or an online event car select\n", CGS_ARTIST_FILE, 1930);
            }
            break;
        }

        case E_EVENT_CHANGE_PLAYER_CAR_COLOUR:
        {
            const ChangePlayerCarColourEvent* lpChangePlayerCarColourEvent =
                reinterpret_cast<const ChangePlayerCarColourEvent*>(lpEvent);
            CGS_ASSERT_AT(( mCarSelectManager.IsInJunkyard() ) || ( mOnlineCarSelectManager.IsInOnlineCarSelect() ),
                       "( mCarSelectManager.IsInJunkyard() ) || ( mOnlineCarSelectManager.IsInOnlineCarSelect() )", CGS_ARTIST_FILE, 1938);

            BrnProgression::CarData* lpCarData = mProgressionManager.GetProfile()->FindCar(mCurrentCarId);

            CarSelectChangeColourAction lChangeCarColourAction;
            lChangeCarColourAction.muPaletteIndex = lpChangePlayerCarColourEvent->muPaletteIndex;
            lChangeCarColourAction.muColourIndex  = lpChangePlayerCarColourEvent->muColourIndex;
            if (lpCarData != 0)
            {
                lpCarData->SetColourIndex(static_cast<s32>(lChangeCarColourAction.muColourIndex));
                lpCarData->SetPaletteIndex(static_cast<s32>(lChangeCarColourAction.muPaletteIndex));
            }
            lpOutputActionQueue->AddGameAction(lChangeCarColourAction);
            break;
        }

        case E_EVENT_PLAYER_CAR_COLOUR_REQUEST:
        {
            PlayerCarColourResponseAction lPlayerCarColourResponseAction;
            const PlayerCarColourRequestEvent* lpPlayerCarColourRequestEvent =
                reinterpret_cast<const PlayerCarColourRequestEvent*>(lpEvent);

            mProgressionManager.GetCarColourAndPalette(lpPlayerCarColourRequestEvent->mCarId,
                                                       lPlayerCarColourResponseAction.muColourIndex,
                                                       lPlayerCarColourResponseAction.muPaletteIndex);
            lpOutputActionQueue->AddGameAction(lPlayerCarColourResponseAction);
            break;
        }

        case E_EVENT_RECORD_PROP_HIT:
        {
            const RecordPropHitEvent* lpHitPropEvent =
                reinterpret_cast<const RecordPropHitEvent*>(lpEvent);
            mStuntManager.OnPropHit(lpHitPropEvent->muZoneId, lpHitPropEvent->muPropId, lpHitPropEvent->mPosition);
            break;
        }

        case E_EVENT_OVERHEAD_SIGN_HIT:
            // Only showtime scores overhead signs.
            if (mModeManager.IsShowtimeGameMode())
            {
                const HitOverheadSignEvent* lpHitSignEvent =
                    reinterpret_cast<const HitOverheadSignEvent*>(lpEvent);
                mModeManager.GetScoringSystem()->GetCrashScorer()->DealWithHitOverheadSign();

                OverheadSignHitAction lHitSignAction;
                lHitSignAction.miPointsAwarded = KI_SCORE_BONUS_PER_OVERHEAD_SIGN;
                lHitSignAction.mu8SignFlags    = lpHitSignEvent->muRaceCarId;
                lpOutputActionQueue->AddGameAction(lHitSignAction);
            }
            break;

        case E_EVENT_REQUEST_PROP_PROGRESSION:
            // The dispatcher's tail posts the profile's hit props once the walk is done.
            mbPropSystemNeedsProgression = true;
            break;

        case E_EVENT_GAME_TRAINING_REQUEST:
        {
            const RequestGameTrainingEvent* lpTrainingRequestEvent =
                reinterpret_cast<const RequestGameTrainingEvent*>(lpEvent);
            mTrainingManager.RequestTraining(static_cast<BrnProgression::ETrainingType>(lpTrainingRequestEvent->meTrainingType));
            break;
        }

        case E_EVENT_CHECK_FOR_COMPLETION:
            mProgressionManager.SendGameCompletionResults(lpOutputActionQueue);
            break;

        case E_EVENT_CHANGE_NETWORK_CAR:
        {
            const ChangeNetworkCarEvent* lpChangeNetworkCarEvent = reinterpret_cast<const ChangeNetworkCarEvent*>(lpEvent);
            SetupNetworkCarAction lSetupNetworkCarAction;
            ::EActiveRaceCarIndex leActiveRaceCarIndex;
            const CarData* lpCarData;

            lpCarData = mModeManager.GetScoringSystem()->GetCarData(lpChangeNetworkCarEvent->mNetworkPlayerID);
            if (lpCarData != 0)
            {
                leActiveRaceCarIndex = lpCarData->GetActiveRaceCarIndex();
                if (leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
                {
                    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 2040);
                    CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 2041);

                    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface::RaceCarState* lpRaceCarState =
                        mLastActiveRaceCarInterface.GetRaceCarState(leActiveRaceCarIndex);
                    CGS_ASSERT_AT(lpRaceCarState != 0, "lpRaceCarState", CGS_ARTIST_FILE, 2044);

                    // The car stays where the remote player's car is.
                    lSetupNetworkCarAction.Construct(
                        mModeManager.GetScoringSystem()->GetPlayerScoringIndex(lpChangeNetworkCarEvent->mNetworkPlayerID),
                        leActiveRaceCarIndex,
                        lpRaceCarState->mTransform.Pos(),
                        lpRaceCarState->mTransform.At(),
                        lpChangeNetworkCarEvent->mCarModelId,
                        lpChangeNetworkCarEvent->mWheelModelId,
                        lpChangeNetworkCarEvent->mf18);

                    char lacUncompressedID[KI_CGSID_STRING_LEN];
                    CgsIDUnCompress(lpChangeNetworkCarEvent->mCarModelId, lacUncompressedID);
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)   // no gpDebugPrint null test: ARTIST 0x823A181C..0x823A1840
                    {
                        *CgsDev::Log::gpDebugPrint << "NWCC: Network car in slot " << static_cast<s32>(leActiveRaceCarIndex)
                                                   << " changed to " << static_cast<u64>(lpChangeNetworkCarEvent->mCarModelId)
                                                   << "(" << lacUncompressedID << ")\n";
                    }
                    lpOutputActionQueue->AddGameAction(lSetupNetworkCarAction);
                }
            }
            break;
        }

        case E_EVENT_PLAYER_ENTERS_RACE_MAP:
        case E_EVENT_LANDMARK_RACES_REQUEST:
            SendSetLandmarkRacesAction(lpOutputActionQueue);
            break;

        case E_EVENT_LANDMARK_ROUTE_REQUEST:
        {
            SendRouteRequestAction(reinterpret_cast<const LandmarkRouteRequestEvent*>(lpEvent),
                                   lpOutputActionQueue,
                                   BrnAI::RouteMapModuleIO::E_OWNER_GUI);

            break;
        }

        case E_EVENT_REQUEST_SPECIFIC_PRESET_RACES:
        {
            const RequestSpecificPreSetRaces* lpRequest =
                reinterpret_cast<const RequestSpecificPreSetRaces*>(lpEvent);
            SendSpecificPreSetRacesModesAction(lpRequest->meRequiredGameMode, lpOutput);
            break;
        }

        case E_EVENT_FINISHED_SYNCING_PLAYERS:
        {
            // ARTIST 0x823A18D0..0x823A18E0 passes the empty one-byte action directly.
            StopModeSplashAction lStopModeSplashAction;
            lpOutputActionQueue->AddGameAction(lStopModeSplashAction);
            break;
        }

        case E_EVENT_MARKED_MAN_LOADED:
            mModeManager.MarkedManLoaded(lpOutputActionQueue);
            break;

        case E_EVENT_FINISHED_SPLASH:
            mModeManager.FinishedSplashScreen();
            break;

        case E_EVENT_COMPLETED_STUNT:
        {
            // Not while the junkyard or the online car select owns the player car.
            if (mCarSelectManager.IsInJunkyard() || mOnlineCarSelectManager.IsInOnlineCarSelect())
            {
                break;
            }

            const CompletedStuntEvent* lpCompletedStuntEvent =
                reinterpret_cast<const CompletedStuntEvent*>(lpEvent);
            CGS_ASSERT_AT(lpCompletedStuntEvent, "lpCompletedStuntEvent", CGS_ARTIST_FILE, 2134);

            CompletedStuntAction lCompletedStuntAction;
            lCompletedStuntAction.muStuntActionComplete         = lpCompletedStuntEvent->muStuntActionComplete;
            lCompletedStuntAction.mfCompletedBarrelRollAngle    = lpCompletedStuntEvent->mfCompletedBarrelRollAngle;
            lCompletedStuntAction.mfCompletedAirSpinAngle       = lpCompletedStuntEvent->mfCompletedAirSpinAngle;
            lCompletedStuntAction.mfCompletedHandbreakTurnAngle = lpCompletedStuntEvent->mfCompletedHandbreakTurnAngle;
            lCompletedStuntAction.mfCompletedDriftTime          = lpCompletedStuntEvent->mfCompletedDriftTime;
            lCompletedStuntAction.mfCompletedDriftDistance      = lpCompletedStuntEvent->mfCompletedDriftDistance;
            lCompletedStuntAction.mbSuccessfulLanding           = lpCompletedStuntEvent->mbSuccessfulLanding;
            lCompletedStuntAction.miCompletedBarrelRolls        = lpCompletedStuntEvent->miCompletedBarrelRolls;
            lpOutputActionQueue->AddGameAction(lCompletedStuntAction);

            mModeManager.ProcessEvent(E_EVENT_COMPLETED_STUNT, lpEvent, mfSimTimeStep);
            mDeveloperChallengeManager.OnStuntOffenceComplete(reinterpret_cast<const u8*>(lpEvent));

            BrnProgression::Profile* lpProfile = mProgressionManager.GetProfile();
            CGS_ASSERT_AT(lpProfile != 0, "lpProfile != NULL", CGS_ARTIST_FILE, 2156);

            s32       liCompletedBarrelRolls = 0;
            f32       lfCompletedAirSpins      = 0.0f;
            f32       lfCompletedHandbrakeTurnAngle   = 0.0f;
            f32       lfCompletedDriftDistance        = 0.0f;

            if ((lpCompletedStuntEvent->muStuntActionComplete & 0x1u) == 0x1u)
            {
                liCompletedBarrelRolls = lpCompletedStuntEvent->miCompletedBarrelRolls;
                mTrainingManager.RequestTraining(BrnProgression::E_TRAINING_TYPE_BARREL_ROLL);
                mAchievementManager.OnBarrelRoll(liCompletedBarrelRolls);
                mModeManager.GetScoringSystem()->PlayerPerformedBarrelRolls(GetPlayerActiveRaceCarIndex(),
                                                                            liCompletedBarrelRolls);
            }
            if ((lpCompletedStuntEvent->muStuntActionComplete & 0x2u) == 0x2u)
            {
                lfCompletedAirSpins = rw::math::fpu::RadToDeg(lpCompletedStuntEvent->mfCompletedAirSpinAngle);
                mAchievementManager.OnFlatSpin(lfCompletedAirSpins);
                mDeveloperChallengeManager.OnFlatSpin(lfCompletedAirSpins);
                if (lfCompletedAirSpins > 90.0f)
                {
                    mTrainingManager.RequestTraining(BrnProgression::E_TRAINING_TYPE_FLAT_SPIN);
                }
            }
            if ((lpCompletedStuntEvent->muStuntActionComplete & 0x4u) == 0x4u)
            {
                mTrainingManager.RequestTraining(BrnProgression::E_TRAINING_TYPE_USES_E_BRAKE);
                lfCompletedHandbrakeTurnAngle = lpCompletedStuntEvent->mfCompletedHandbreakTurnAngle;
            }
            if ((lpCompletedStuntEvent->muStuntActionComplete & 0x40u) == 0x40u)
            {
                lfCompletedDriftDistance = lpCompletedStuntEvent->mfCompletedDriftDistance;
            }
            lpProfile->SetBestStuntStats(liCompletedBarrelRolls, lfCompletedAirSpins, lfCompletedHandbrakeTurnAngle, lfCompletedDriftDistance);
            break;
        }

        case E_EVENT_INPROGRESS_STUNT:
        {
            // Not while the junkyard or the online car select owns the player car.
            if (mCarSelectManager.IsInJunkyard() || mOnlineCarSelectManager.IsInOnlineCarSelect())
            {
                break;
            }

            const InProgressStuntEvent* lpInProgressStuntEvent =
                reinterpret_cast<const InProgressStuntEvent*>(lpEvent);
            CGS_ASSERT_AT(lpInProgressStuntEvent, "lpInProgressStuntEvent", CGS_ARTIST_FILE, 2223);

            // The console adds the player's leg distance to the record's mfConvoyLegDistance without
            // writing that word first (0x823A1D84), so its sum starts from whatever the stack slot held.
            InProgressStuntAction lInProgressStuntAction;
            lInProgressStuntAction.muStuntActionInProgress        = lpInProgressStuntEvent->muStuntActionInProgress;
            lInProgressStuntAction.mfInProgressBarrelRollAngle    = lpInProgressStuntEvent->mfInProgressBarrelRollAngle;
            lInProgressStuntAction.mfInProgressAirSpinAngle       = lpInProgressStuntEvent->mfInProgressAirSpinAngle;
            lInProgressStuntAction.mfInProgressHandbreakTurnAngle = lpInProgressStuntEvent->mfInProgressHandbreakTurnAngle;
            lInProgressStuntAction.mfInProgressDriftTime          = lpInProgressStuntEvent->mfInProgressDriftTime;
            lInProgressStuntAction.mfInProgressDriftDistance      = lpInProgressStuntEvent->mfInProgressDriftDistance;

            // In a convoy of two or more: find the player, report its leg distance and the car ahead.
            if ((lInProgressStuntAction.muStuntActionInProgress & 0x80u) == 0x80u &&
                lpInProgressStuntEvent->miConvoyMemberCount > 1)
            {
                const EActiveRaceCarIndex lePlayerIndex = GetPlayerActiveRaceCarIndex();
                s32 liConvoyIndex = 0;
                for (; liConvoyIndex < lpInProgressStuntEvent->miConvoyMemberCount; ++liConvoyIndex)
                {
                    if (lpInProgressStuntEvent->maConvoyMemberARCIs[liConvoyIndex] == lePlayerIndex)
                    {
                        lInProgressStuntAction.mfConvoyLegDistance += lpInProgressStuntEvent->maConvoyLegDistances[liConvoyIndex];
                        lInProgressStuntAction.miCarInFrontIndex =
                            (liConvoyIndex > 0) ? lpInProgressStuntEvent->maConvoyMemberARCIs[liConvoyIndex - 1] : -1;
                        break;
                    }
                }
                CGS_ASSERT_AT(liConvoyIndex < lpInProgressStuntEvent->miConvoyMemberCount,
                           "Player supposed to be in convoy, but not found in CarIndices", CGS_ARTIST_FILE, 2272);
            }
            else
            {
                lInProgressStuntAction.mfConvoyLegDistance = 0.0f;
                lInProgressStuntAction.miCarInFrontIndex   = -1;
            }

            lpOutputActionQueue->AddGameAction(lInProgressStuntAction);
            mModeManager.ProcessEvent(E_EVENT_INPROGRESS_STUNT, lpEvent, mfSimTimeStep);
            break;
        }

        case E_EVENT_FINISHED_MAP_PAN:
            mModeManager.FinishedMapPan();
            break;

        case E_EVENT_ONLINE_CAR_SELECT:
            meControllerState = E_CONTROLLERSTATE_CAR_SELECT;
            break;

        case E_EVENT_ONLINE_GAME_LAUNCHED:
        {
            const OnlineGameLaunchedEvent* lpLaunchedEvent =
                reinterpret_cast<const OnlineGameLaunchedEvent*>(lpEvent);
            CGS_ASSERT_AT(lpLaunchedEvent, "lpLaunchedEvent", CGS_ARTIST_FILE, 2306);

            if (lpLaunchedEvent->mbSuccessfulLaunch)
            {
                if (mCarSelectManager.IsInJunkyard())
                {
                    mCarSelectManager.ForceExitJunkyard(lpOutputActionQueue, true);
                }
                mStreetManager.ProcessOnlineGameLaunchedEvent();

                const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface =
                    &mLastActiveRaceCarInterface;
                CGS_ASSERT_AT(lpActiveRaceCarInterface->IsPlayerCarActive(),
                           "lpActiveRaceCarInterface->IsPlayerCarActive()", CGS_ARTIST_FILE, 2322);

                mOnlineCarSelectManager.EnterOnlineCarSelect(lpOutputActionQueue, lpActiveRaceCarInterface->GetPlayerPosition(),
                        lpActiveRaceCarInterface->GetPlayerDirection(),
                                                             lpLaunchedEvent->miVehicleClassLimit,
                                                             lpLaunchedEvent->mbHostChoiceCarAndNotHost);
            }
            break;
        }

        case E_EVENT_START_NETWORK_GAME:
        {
            const StartNetworkGameEvent* lpStartNetworkGameEvent =
                reinterpret_cast<const StartNetworkGameEvent*>(lpEvent);
            CGS_ASSERT_AT(lpStartNetworkGameEvent, "lpStartNetworkGameEvent", CGS_ARTIST_FILE, 2338);

            if (lpStartNetworkGameEvent->mbRefreshOnly)
            {
                CGS_ASSERT_AT(IsOnlineFreeBurnLobby(lpStartNetworkGameEvent->meGameMode),
                           "GsmIO::IsOnlineFreeBurnLobby(lpStartNetworkGameEvent->meGameMode)", CGS_ARTIST_FILE, 2343);
                mNetworkRoundManager.NetworkGameStarted(lpStartNetworkGameEvent);
                mNetworkRoundManager.OnRoundStart();
                break;
            }

            if (IsOnlineFreeBurnLobby(lpStartNetworkGameEvent->meGameMode))
            {
                const BrnNetwork::NetworkPlayerID lLocalNetworkPlayerID = lpStartNetworkGameEvent->mLocalNetworkPlayerID;
                CGS_ASSERT_AT(lpStartNetworkGameEvent->miNumRaceCars > 0, "lpStartNetworkGameEvent->miNumRaceCars > 0", CGS_ARTIST_FILE, 2356);

                for (s32 liRaceCar = 0; liRaceCar < lpStartNetworkGameEvent->miNumRaceCars; ++liRaceCar)
                {
                    if (lLocalNetworkPlayerID == lpStartNetworkGameEvent->maNetworkPlayerID[liRaceCar])
                    {
                        OnSpecialEventPlayerCarChange(lpStartNetworkGameEvent->maCarIds[liRaceCar], 0, lpOutputActionQueue, true);
                        break;
                    }
                }

                // A running online mode keeps going unless the start forces the lobby.
                if (mModeManager.IsOnlineGameMode() && !lpStartNetworkGameEvent->mbForceStartFreeburnLobby)
                {
                    break;
                }

                mTrainingManager.ForceUnpause(lpOutputActionQueue);

                if (lpStartNetworkGameEvent->mbIsStartingGameAfterPlayerJoin)
                {
                    if (mCarSelectManager.IsInJunkyard())
                    {
                        mCarSelectManager.ForceExitJunkyard(lpOutputActionQueue, false);
                    }

                    StartGameThroughPlayerJoinAction lStartGameThroughPlayerJoinAction;
                    lpOutputActionQueue->AddGameAction(lStartGameThroughPlayerJoinAction);
                }
            }

            muNetworkGameRandomSeed = lpStartNetworkGameEvent->muRandomSeedForGame;
            mNetworkRoundManager.NetworkGameStarted(lpStartNetworkGameEvent);
            GetOnlineFlybyManager()->SetRandomNetworkGameSeed(lpStartNetworkGameEvent->muRandomSeedForGame);
            break;
        }

        case E_EVENT_START_NETWORK_ROUND:
        {
            StartGameModeParams lStartGameModeParams;

            // Every gate reads the game event the NetworkRoundManager latched, not this one.

            if (IsOnlineFreeBurnLobby(mNetworkRoundManager.GetNetworkGameEvent()->meGameMode) &&
                IsOnlineFreeBurnLobby(mModeManager.GetCurrentGameModeType()) &&
                !mNetworkRoundManager.GetNetworkGameEvent()->mbForceStartFreeburnLobby)
            {
                break;
            }
            if (IsOnlineFreeBurnLobby(mNetworkRoundManager.GetNetworkGameEvent()->meGameMode) &&
                mNetworkRoundManager.GetTotalRounds() - 1 == mNetworkRoundManager.GetCurrentRound())
            {
                break;
            }

            mModeManager.CancelFreeburnChallenge(lpOutputActionQueue);

            const StartNetworkRoundEvent* lpStartNetworkRoundEvent =
                reinterpret_cast<const StartNetworkRoundEvent*>(lpEvent);
            CGS_ASSERT_AT(lpStartNetworkRoundEvent, "lpStartNetworkRoundEvent", CGS_ARTIST_FILE, 2427);
            mNetworkRoundManager.NetworkRoundStarted(lpStartNetworkRoundEvent);

            SetInModeStartRegionAction lStartRegionAction;
            lStartRegionAction.mbInModeStartRegion = false;
            mModeManager.ClearModeStartRegion();
            // ARTIST 0x823A225C reads this unit's K_INVALID_LANDMARK (.data 0x82CDB9B0); +0x03 is
            // padding the console never writes.
            lStartRegionAction.mCurrentLandmarkIndex = K_INVALID_LANDMARK;
            lpOutputActionQueue->AddGameAction(lStartRegionAction);

            mMugshotManager.OnRoundStart();
            mPaybackManager.OnRoundStart();
            mNetworkRoundManager.OnRoundStart();
            mTakedownManager.ClearAllTakedowns(lpOutputActionQueue);

            lStartGameModeParams.Construct(mNetworkRoundManager.GetNetworkGameEvent()->meGameMode,
                                           mLastActiveRaceCarInterface.GetPlayerPosition(),
                                           E_GAMEMODESTARTMECHANISM_DEFAULT);
            mModeManager.StartGameMode(lpOutput, &lStartGameModeParams);
            mNetworkRoundManager.PreparedForMode();

            if (!IsOnlineFreeBurnLobby(mNetworkRoundManager.GetNetworkGameEvent()->meGameMode))
            {
                SetInActiveGameModeState();
            }
            break;
        }

        case E_EVENT_ONLINE_PLAYER_ADDED:
        {
            const OnlinePlayerAddedEvent* lpPlayerAddedEvent =
                reinterpret_cast<const OnlinePlayerAddedEvent*>(lpEvent);
            CGS_ASSERT_AT(lpPlayerAddedEvent, "lpPlayerAddedEvent", CGS_ARTIST_FILE, 2463);

            if (IsOnlineFreeBurnLobby(mModeManager.GetCurrentGameModeType()))
            {
                if (mModeManager.GetScoringSystem()->GetCarData(lpPlayerAddedEvent->mNetworkPlayerID) == 0)
                {
                    OnlinePlayerAddedAction lPlayerAddedAction;
                    lPlayerAddedAction.SetPlayerScoringIndex(
                        mModeManager.GetScoringSystem()->AddPlayer(lpPlayerAddedEvent->mNetworkPlayerID, lpPlayerAddedEvent->meTeam));
                    lPlayerAddedAction.mModelID                = lpPlayerAddedEvent->mModelID;
                    lPlayerAddedAction.mfBaseDeformationAmount = lpPlayerAddedEvent->mf18;
                    lPlayerAddedAction.mWheelID                = lpPlayerAddedEvent->mWheelID;
                    lPlayerAddedAction.meTeam                  = lpPlayerAddedEvent->meTeam;
                    lPlayerAddedAction.mAddedPlayerNetworkID   = lpPlayerAddedEvent->mNetworkPlayerID;
                    lPlayerAddedAction.mu16CarColourIndex      = lpPlayerAddedEvent->mu16CarColourIndex;
                    lPlayerAddedAction.mu16CarPaintFinishIndex = lpPlayerAddedEvent->mu16CarPaintFinishIndex;
                    lpOutputActionQueue->AddGameAction(lPlayerAddedAction);

                    char lacUncompressedID[KI_CGSID_STRING_LEN];
                    CgsIDUnCompress(lpPlayerAddedEvent->mModelID, lacUncompressedID);
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "NWCC: Added network car driving " << lpPlayerAddedEvent->mModelID
                                                   << "(" << lacUncompressedID << ")\n";
                    }
                }

                if (!lpPlayerAddedEvent->mbIsLocalPlayer)
                {
                    mModeManager.NetworkPlayerAdded(lpPlayerAddedEvent->mNetworkPlayerID, lpOutputActionQueue,
                                                    lpInput->GetPlayerStatusInterface()->GetLocalPlayerIsHost());
                }
                else if (!lpInput->GetPlayerStatusInterface()->GetLocalPlayerIsHost())
                {
                    // The local player joined somebody else's lobby: the first join tip not seen yet.
                    BrnProgression::Profile* lpProfile = mProgressionManager.GetProfile();
                    if (!lpProfile->HasPlayerSeenTrainingType(BrnProgression::E_TRAINING_TYPE_JOIN_FREEBURN_ONLINE))
                    {
                        mTrainingManager.RequestTraining(BrnProgression::E_TRAINING_TYPE_JOIN_FREEBURN_ONLINE);
                    }
                    else if (!lpProfile->HasPlayerSeenTrainingType(BrnProgression::E_TRAINING_TYPE_JOIN_FREEBURN_ONLINE_2))
                    {
                        mTrainingManager.RequestTraining(BrnProgression::E_TRAINING_TYPE_JOIN_FREEBURN_ONLINE_2);
                    }
                    else if (!lpProfile->HasPlayerSeenTrainingType(BrnProgression::E_TRAINING_TYPE_JOIN_FREEBURN_ONLINE_3))
                    {
                        mTrainingManager.RequestTraining(BrnProgression::E_TRAINING_TYPE_JOIN_FREEBURN_ONLINE_3);
                    }
                }
            }

            mModeManager.GetScoringSystem()->AddPlayerBurnoutSkillz(lpPlayerAddedEvent->mNetworkPlayerID,
                                                                    mLocalPlayerNetworkID);
            break;
        }

        case E_EVENT_ONLINE_PLAYER_FINALISED:
        {
            const OnlinePlayerFinalisedEvent* lpPlayerFinalisedEvent =
                reinterpret_cast<const OnlinePlayerFinalisedEvent*>(lpEvent);
            CGS_ASSERT_AT(lpPlayerFinalisedEvent, "lpPlayerFinalisedEvent", CGS_ARTIST_FILE, 2529);

            if (IsOnlineFreeBurnLobby(mModeManager.GetCurrentGameModeType()) &&
                lpPlayerFinalisedEvent->mNetworkPlayerID != mLocalPlayerNetworkID)
            {
                mModeManager.NetworkPlayerFinalised(lpPlayerFinalisedEvent->mNetworkPlayerID, lpOutputActionQueue,
                                                    lpInput->GetPlayerStatusInterface()->GetLocalPlayerIsHost());
            }
            break;
        }

        case E_EVENT_ONLINE_PLAYER_REMOVED:
        {
            const OnlinePlayerRemovedEvent* lpPlayerRemovedEvent =
                reinterpret_cast<const OnlinePlayerRemovedEvent*>(lpEvent);
            CGS_ASSERT_AT(lpPlayerRemovedEvent, "lpPlayerRemovedEvent", CGS_ARTIST_FILE, 2548);

            mModeManager.NetworkPlayerRemoved(lpPlayerRemovedEvent->mNetworkPlayerID, lpOutputActionQueue,
                                              lpInput->GetPlayerStatusInterface()->GetLocalPlayerIsHost());
            mModeManager.GetScoringSystem()->ClearPlayersBurnoutSkillzData(lpPlayerRemovedEvent->mNetworkPlayerID);

            if (IsOnlineFreeBurnLobby(mModeManager.GetCurrentGameModeType()))
            {
                const CarData* lpCarData = mModeManager.GetScoringSystem()->GetCarData(lpPlayerRemovedEvent->mNetworkPlayerID);
                if (lpCarData != 0 && lpCarData->GetActiveRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_INVALID)
                {
                    OnlinePlayerRemovedAction lPlayerRemovedAction;
                    lPlayerRemovedAction.SetActiveRaceCarIndex(lpCarData->GetActiveRaceCarIndex());
                    lPlayerRemovedAction.mbIsLocalPlayerInGame = lpPlayerRemovedEvent->mbIsLocalPlayerInGame;
                    lpOutputActionQueue->AddGameAction(lPlayerRemovedAction);
                }
                mModeManager.GetScoringSystem()->RemovePlayer(lpPlayerRemovedEvent->mNetworkPlayerID);
            }
            break;
        }

        case E_EVENT_ONLINE_ROAD_RULES_PB_RECV:
            mStreetManager.ProcessNetworkHighScoreEvent(
                lpOutput, reinterpret_cast<const OnlineRoadRulesPersonalBestRecvEvent*>(lpEvent));
            break;

        case E_EVENT_ONLINE_ROAD_RULES_UPLOADED:
            mStreetManager.ProcessUploadEvent(
                reinterpret_cast<const OnlineRoadRulesUploadedEvent*>(lpEvent));
            break;

        case E_EVENT_ONLINE_ROAD_RULES_DOWNLOADED:
            mStreetManager.ProcessDownloadEvent(
                reinterpret_cast<const OnlineRoadRulesDownloadedEvent*>(lpEvent));
            break;

        case E_EVENT_PLAYER_ACCEPTED_MODE:
        {
            const PlayerAcceptedModeEvent* lpAcceptedModeEvent =
                reinterpret_cast<const PlayerAcceptedModeEvent*>(lpEvent);

            // Only when no mode is running. The start is always an offline race through the default
            // mechanism; the event supplies only the checkpoints.
            if (!mModeManager.IsInGameMode())
            {
                StartGameModeParams lStartGameModeParams;
                lStartGameModeParams.Construct(E_MODE_OFFLINE_RACE,
                                               mLastActiveRaceCarInterface.GetPlayerPosition(),
                                               E_GAMEMODESTARTMECHANISM_DEFAULT);

                for (s32 liLandmarkIndex = 0; liLandmarkIndex < lpAcceptedModeEvent->muNumLandmarks; ++liLandmarkIndex)
                {
                    lStartGameModeParams.AddCheckpoint(lpAcceptedModeEvent->maLandmarkIndices[liLandmarkIndex],
                                                       lpAcceptedModeEvent->mauLandmarkSectionIds[liLandmarkIndex]);
                }

                mModeManager.StartGameMode(lpOutput, &lStartGameModeParams);
            }
            break;
        }

        case E_EVENT_RIVAL_SHUTDOWN_DISPLAY_FINSHED:
            mProgressionManager.ShowShutDownAllIfNeeded();
            break;

        case E_EVENT_RESULTS_FINISHED:
            mModeManager.ResultsAccept();
            mProgressionManager.SetCheckForAllEventTypeComplete();
            break;

        case E_EVENT_STREAMING_COMPLETE:
            ProcessStreamingCompleteEvent(reinterpret_cast<const StreamingCompleteEvent*>(lpEvent),
                                          lpOutputActionQueue);
            break;

        case E_EVENT_GAME_START:
            if (mbWaitForStreaming)
            {
                OnProfileLoaded(lpOutput, lpOutputActionQueue);
                WaitForStreaming(lpOutputActionQueue);
            }
            break;

        case E_EVENT_VEHICLE_IMPACT:
        {
            const VehicleImpactEvent* lpImpactEvent =
                reinterpret_cast<const VehicleImpactEvent*>(lpEvent);
            SendVehicleImpactMessages(lpImpactEvent, lpOutputActionQueue);

            if (lpImpactEvent->meAggressorActiveRaceCarIndex == GetPlayerActiveRaceCarIndex())
            {
                mModeManager.GetScoringSystem()->OnPlayerHitsRival(static_cast<BrnPhysics::Vehicle::EImpactType>(lpImpactEvent->meImpactType));
                mRumbleManager.OnVehicleAggressorImpact(static_cast<BrnPhysics::Vehicle::EImpactType>(lpImpactEvent->meImpactType));
            }
            if (lpImpactEvent->meVictimActiveRaceCarIndex == GetPlayerActiveRaceCarIndex())
            {
                mRumbleManager.OnVehicleVictimImpact(static_cast<BrnPhysics::Vehicle::EImpactType>(lpImpactEvent->meImpactType));
            }
            break;
        }

        case E_EVENT_PLAYER_FINISHED_MODE:
            mModeManager.PlayerFinishedMode(reinterpret_cast<const PlayerFinishedModeEvent*>(lpEvent));
            mTakedownManager.ClearRaceCarData();
            break;

        case E_EVENT_PLAYER_EXITED_MODE:
            mModeManager.UserCancelCurrentMode();
            mTakedownManager.ClearRaceCarData();
            break;

        case E_EVENT_REQUEST_INVITE:
        {
            const RequestInviteEvent* lpRequestInviteEvent =
                reinterpret_cast<const RequestInviteEvent*>(lpEvent);
            CGS_ASSERT_AT(lpRequestInviteEvent, "lpRequestInviteEvent", CGS_ARTIST_FILE, 2704);

            GetGameStateInviteManager()->RequestInvite(lpRequestInviteEvent->mInviteParams);

            // With no mode running and no user change needed the invite starts straight away (after an
            // unforced autosave); otherwise the player is asked first.
            if (!mModeManager.IsInGameMode() && !lpRequestInviteEvent->mInviteParams.mbIsLocalUserChangeNeeded)
            {
                RequestAutoSaveAction lRequestAutosaveAction;
                lRequestAutosaveAction.mbForceAutosave = false;
                lpOutputActionQueue->AddGameAction(lRequestAutosaveAction);
                GetGameStateInviteManager()->StartPrepareForInvite();
            }
            else
            {
                PromptDoInviteAction lPromptDoInviteAction;
                lpOutputActionQueue->AddGameAction(lPromptDoInviteAction);
            }
            break;
        }

        case E_EVENT_PREPARE_FOR_INVITE:
            GetGameStateInviteManager()->StartPrepareForInvite();
            if (mModeManager.IsInGameMode())
            {
                mModeManager.UserCancelCurrentMode();
            }
            break;

        case E_EVENT_UPDATE_PREPARE_FOR_INVITE:
        {
            UpdatePrepareForInviteAction lUpdatePrepareForInviteAction;
            lpOutputActionQueue->AddGameAction(lUpdatePrepareForInviteAction);

            // The game state is ready once no mode runs and the player is out of the junkyard.
            if (!mModeManager.IsInGameMode() && !mCarSelectManager.IsInJunkyard())
            {
                PreparedForInviteAction lPreparedForInviteAction;
                lPreparedForInviteAction.meModulePreparedForInvite = 0;   // E_MODULE_PREPARED_FOR_INVITE_GAME_STATE
                lpOutputActionQueue->AddGameAction(lPreparedForInviteAction);
            }
            break;
        }

        case E_EVENT_PREPARED_FOR_INVITE:
        {
            const PreparedForInviteEvent* lpPreparedForInviteEvent =
                reinterpret_cast<const PreparedForInviteEvent*>(lpEvent);
            CGS_ASSERT_AT(lpPreparedForInviteEvent, "lpPreparedForInviteEvent", CGS_ARTIST_FILE, 2762);

            PreparedForInviteAction lPreparedForInviteAction;
            lPreparedForInviteAction.meModulePreparedForInvite = lpPreparedForInviteEvent->meModulePreparedForInvite;
            lpOutputActionQueue->AddGameAction(lPreparedForInviteAction);
            break;
        }

        case E_EVENT_PERFORM_INVITE:
        {
            const PerformInviteEvent* lpPerformInviteEvent =
                reinterpret_cast<const PerformInviteEvent*>(lpEvent);
            CGS_ASSERT_AT(lpPerformInviteEvent, "lpPerformInviteEvent", CGS_ARTIST_FILE, 2775);

            PerformInviteAction lPerformInviteAction;
            lPerformInviteAction.mInviteParams = lpPerformInviteEvent->mInviteParams;
            lpOutputActionQueue->AddGameAction(lPerformInviteAction);
            mModeManager.GetScoringSystem()->ClearDisconnectedPlayers();
            break;
        }

        case E_EVENT_INVITE_COMPLETE:
        {
            const InviteCompleteEvent* lpInviteCompleteEvent =
                reinterpret_cast<const InviteCompleteEvent*>(lpEvent);
            CGS_ASSERT_AT(lpInviteCompleteEvent, "lpInviteCompleteEvent", CGS_ARTIST_FILE, 2791);

            InviteCompleteAction lInviteCompleteAction;
            lInviteCompleteAction.mbSuccess = lpInviteCompleteEvent->mbSuccess;
            lpOutputActionQueue->AddGameAction(lInviteCompleteAction);
            break;
        }

        case E_EVENT_TRAFFIC_CHECKING:
        {
            const TrafficCheckingEvent* lpVcEvent =
                reinterpret_cast<const TrafficCheckingEvent*>(lpEvent);
            CGS_ASSERT_AT(lpVcEvent != 0, "lpVcEvent != NULL", CGS_ARTIST_FILE, 2807);

            TrafficCheckingAction lTrafficCheckingAction;
            lTrafficCheckingAction.muVehicleIndex = lpVcEvent->muVehicleIndex;
            lpOutputActionQueue->AddGameAction(lTrafficCheckingAction);
            mRumbleManager.OnTrafficCheck();
            break;
        }

        case E_EVENT_CRASH_COMBO_ITEM:
        {
            CrashModeScoring* lpCrashScorer = mModeManager.GetScoringSystem()->GetCrashScorer();
            CGS_ASSERT_AT(lpCrashScorer != 0, "lpCrashScorer != NULL", CGS_ARTIST_FILE, 2824);

            const CrashComboItemEvent* lpComboEvent =
                reinterpret_cast<const CrashComboItemEvent*>(lpEvent);
            CrashComboAction lComboAction;
            lComboAction.meEntryType = lpComboEvent->meEntryType;
            lComboAction.mfValue     = lpComboEvent->mfValue;
            lpOutputActionQueue->AddGameAction(lComboAction);
            lpCrashScorer->DealWithComboItem(lpComboEvent);
            break;
        }

        case E_EVENT_NEAR_MISS_SCORED:
        {
            const NearMissScoredEvent* lpNearMissEvent =
                reinterpret_cast<const NearMissScoredEvent*>(lpEvent);
            NearMissAction lNearMissAction;
            lNearMissAction.miCount        = lpNearMissEvent->miCount;
            lNearMissAction.meNearMissType = lpNearMissEvent->meNearMissType;
            lpOutputActionQueue->AddGameAction(lNearMissAction);
            break;
        }

        case E_EVENT_NEAR_MISS:
        case E_EVENT_NEAR_MISS_CHAIN_COMPLETED:
        case E_EVENT_FREEBURN_CHALLENGE_ACTION_SUCCESS:
        case E_EVENT_FREEBURN_CHALLENGE_RESET:
        case E_EVENT_FREEBURN_CHALLENGE_RESET_ALL_ACTIONS:
            mModeManager.ProcessEvent(static_cast<EGameEventType>(liEventType), lpEvent, mfSimTimeStep);
            break;

        case E_EVENT_DRIFTING:
        {
            const DriftingEvent* lpDriftingEvent =
                reinterpret_cast<const DriftingEvent*>(lpEvent);
            DriftingAction lAction;
            lAction.mfDistance = lpDriftingEvent->mfDistance;
            lpOutputActionQueue->AddGameAction(lAction);
            mModeManager.ProcessEvent(E_EVENT_DRIFTING, lpEvent, mfSimTimeStep);
            break;
        }

        case E_EVENT_SPINNING:
        {
            const SpinningEvent* lpSpinningEvent =
                reinterpret_cast<const SpinningEvent*>(lpEvent);
            SpinningAction lAction;
            lAction.mfSpinAngle = lpSpinningEvent->mfSpinAngle;
            lpOutputActionQueue->AddGameAction(lAction);
            break;
        }

        case E_EVENT_IN_AIR:
        {
            const InAirEvent* lpInAirEvent =
                reinterpret_cast<const InAirEvent*>(lpEvent);
            CGS_ASSERT_AT(lpInAirEvent, "lpInAirEvent", CGS_ARTIST_FILE, 2878);

            InAirAction lAction;
            lAction.mfCumulativeAirTime  = lpInAirEvent->mfCumulativeAirTime;
            lAction.mfCurrentJumpAirTime = lpInAirEvent->mfCurrentJumpAirTime;
            lpOutputActionQueue->AddGameAction(lAction);

            BrnProgression::Profile* lpProfile = mProgressionManager.GetProfile();
            CGS_ASSERT_AT(lpProfile != 0, "lpProfile != NULL", CGS_ARTIST_FILE, 2886);
            lpProfile->SetNewAirMaximum(lpInAirEvent->mfCurrentJumpAirTime);

            mModeManager.ProcessEvent(E_EVENT_IN_AIR, lpEvent, mfSimTimeStep);
            break;
        }

        case E_EVENT_ONCOMING:
        {
            const OncomingEvent* lpOncomingEvent =
                reinterpret_cast<const OncomingEvent*>(lpEvent);
            OncomingAction lAction;
            lAction.mfDistance = lpOncomingEvent->mfDistance;
            lpOutputActionQueue->AddGameAction(lAction);

            BrnProgression::Profile* lpProfile = mProgressionManager.GetProfile();
            CGS_ASSERT_AT(lpProfile != 0, "lpProfile != NULL", CGS_ARTIST_FILE, 2902);
            lpProfile->SetNewOncomingMaximum(lAction.mfDistance);

            mModeManager.ProcessEvent(E_EVENT_ONCOMING, lpEvent, mfSimTimeStep);
            break;
        }

        case E_EVENT_ONCOMING_COMPLETED:
            mModeManager.ProcessEvent(E_EVENT_ONCOMING_COMPLETED, lpEvent, mfSimTimeStep);
            break;

        case E_EVENT_TAILGATING:
        {
            const TailgatingEvent* lpTailgatingEvent =
                reinterpret_cast<const TailgatingEvent*>(lpEvent);
            TailgatingAction lAction;
            lAction.mfDistance          = lpTailgatingEvent->mfDistance;
            lAction.meTailgatedCarIndex = static_cast< ::EActiveRaceCarIndex>(lpTailgatingEvent->meTailgatedCarIndex);
            lpOutputActionQueue->AddGameAction(lAction);
            break;
        }

        case E_EVENT_EVENT_STATE_REQUEST:
        {
            // Every event the player has discovered, answered as action 179 (the whole 1404-byte
            // array, count word included).
            const BrnProgression::Profile* lpProfile = mProgressionManager.GetProfile();

            EventStateResponseAction lAction;
            lAction.maEvents.Construct();

            for (s32 liEventIndex = 0; liEventIndex < static_cast<s32>(lpProfile->GetEventCount()); ++liEventIndex)
            {
                const BrnProgression::ProfileEvent* lpProfileEvent = lpProfile->GetEvent(liEventIndex);
                if (lpProfileEvent->IsFlagSet(BrnProgression::ProfileEvent::E_FLAG_DISCOVERED))
                {
                    lAction.maEvents.Append(*lpProfileEvent);
                }
            }

            lpOutputActionQueue->AddGameAction(lAction);
            break;
        }

        case E_EVENT_GAME_STATS_REQUEST:
        {
            const s32 liNumChallengesCompleted = mModeManager.GetChallengeManager()->CountCompletedChallenges();

            GameStatsResponseAction lAction;
            mProgressionManager.GetGameStats(&lAction.mGameStats, &mStuntManager, liNumChallengesCompleted);

            lpOutputActionQueue->AddGameAction(lAction);
            break;
        }

        case E_EVENT_RANK_INFO_REQUEST:
        {
            RankInfoResponseAction lAction;

            lAction.SetProgressionRanks(
                static_cast<s8>(mProgressionManager.GetProgressionRank()),
                static_cast<s32>(mProgressionManager.GetProgressionData()->GetProgressionRankCount()),
                static_cast<s8>(mProgressionManager.GetProgressionRankForGameMode(E_MODE_OFFLINE_RACE)),
                static_cast<s8>(mProgressionManager.GetProgressionRankForGameMode(E_MODE_ROAD_RAGE)),
                static_cast<s8>(mProgressionManager.GetProgressionRankForGameMode(E_MODE_STUNT_ATTACK)),
                static_cast<s8>(mProgressionManager.GetProgressionRankForGameMode(E_MODE_MARKED_MAN)));
            lAction.SetProgressionRankEventWins(
                mProgressionManager.GetProfile()->GetNumRankWinsForGameMode(E_MODE_OFFLINE_RACE),
                mProgressionManager.GetProfile()->GetNumRankWinsForGameMode(E_MODE_ROAD_RAGE),
                mProgressionManager.GetProfile()->GetNumRankWinsForGameMode(E_MODE_STUNT_ATTACK),
                mProgressionManager.GetProfile()->GetNumRankWinsForGameMode(E_MODE_MARKED_MAN));
            // Stamped after SetProgressionRanks, so that setter's own last-rank assert never sees it.
            if (mProgressionManager.PlayerHasFinishedLastRank())
            {
                lAction.SetPlayerHasFinishedLastRank();
            }
            lpOutputActionQueue->AddGameAction(lAction);
            break;
        }

        case E_EVENT_PLAYER_INFO_REQUEST:
        {
            BrnProgression::Profile* lpProfile = mProgressionManager.GetProfile();

            PlayerInfoResponseAction lAction;
            lAction.mPlayerInfo.Construct(lpProfile->GetName(), mCurrentCarId, 0, 0,
                                                            lpProfile->GetCarCount(), 0, 0);
            if (lpProfile->FindCar(mCurrentCarId) == 0)
            {
                lAction.mbIsCarDamaged = true;
            }
            else
            {
                lAction.mbIsCarDamaged =
                    (lpProfile->GetPlayerBaseDeformAmount(mCurrentCarId) != 0.0f);
            }
            lpOutputActionQueue->AddGameAction(lAction);
            break;
        }

        case E_EVENT_UNLOCKED_LIVERY_REQUEST:
        {
            const UnlockedLiveryRequest* lpUnlockedLiveryEvent =
                reinterpret_cast<const UnlockedLiveryRequest*>(lpEvent);
            CGS_ASSERT_AT(lpUnlockedLiveryEvent, "lpUnlockedLiveryEvent", CGS_ARTIST_FILE, 3027);

            BrnProgression::DerivedCarArray lDerivedCarArray;
            lDerivedCarArray.ConstructColourLiveryList(mpVehicleList, lpUnlockedLiveryEvent->mCgsID);

            // Online, the family is only unlocked when the player owns the car asked about.
            if (!mOnlineCarSelectManager.IsInOnlineCarSelect() ||
                mProgressionManager.IsCarUnlocked(lpUnlockedLiveryEvent->mCgsID))
            {
                mProgressionManager.UnlockDerivedCarCollection(lDerivedCarArray);
            }

            // Every unlocked member, and online every base car of the family as well.
            UnlockedLiveryResponseAction lAction;
            lAction.maCars.Clear();
            for (u32 luCar = 0; luCar < lDerivedCarArray.GetLength(); ++luCar)
            {
                const CgsID lCarId = lDerivedCarArray.GetItem(luCar);
                if (mProgressionManager.IsCarUnlocked(lCarId) ||
                    (mOnlineCarSelectManager.IsInOnlineCarSelect() &&
                     mpVehicleList->GetVehicleData(lCarId)->GetParentId() == 0))
                {
                    lAction.maCars.Append(lCarId);
                }
            }
            lpOutputActionQueue->AddGameAction(lAction);
            break;
        }

        case E_EVENT_CAR_SELECTION_REQUEST:
        {
            CarSelectionResponseAction lAction;
            s32 liCarIndex;
            s32 liNumCarsInResponse;
            BrnProgression::Profile* lpProfile;

            GetListOfPlayerSelectableVehicles(lAction.maCars);
            lAction.mHasBeenDrivenBitArray.UnSetAll();
            lAction.mWreckedArray.UnSetAll();
            lAction.miMaxAvailableCars = mProgressionManager.GetMaxCarCount();
            lpProfile = mProgressionManager.GetProfile();

            CGS_ASSERT_AT(lpProfile != 0, "lpProfile", CGS_ARTIST_FILE, 3079);

            liNumCarsInResponse = static_cast<s32>(lAction.maCars.GetLength());
            for (liCarIndex = 0; liCarIndex < liNumCarsInResponse; ++liCarIndex)
            {
                const BrnProgression::CarData* lpCarData;
                const BrnProgression::LiveryData* lpLiveryData;
                const BrnResource::VehicleListEntry* lpVehicleListEntry;
                CgsID lBaseCarID;

                // Wrecked: a car the profile does not own yet, or one it owns still deformed.
                lpCarData = lpProfile->FindCar(lAction.maCars.GetItem(liCarIndex));
                if (lpCarData != 0)
                {
                    lAction.mWreckedArray.SetBitToBool(liCarIndex, lpCarData->GetUnlockDeformationAmount() > 0.0f);
                }
                else
                {
                    lAction.mWreckedArray.SetBit(liCarIndex);
                }

                // Driven: the livery chosen for the car's base car has distance on it; a colour livery is keyed on its parent.
                lpVehicleListEntry = mpVehicleList->GetVehicleData(lAction.maCars.GetItem(liCarIndex));
                CGS_ASSERT_AT(lpVehicleListEntry != 0, "lpVehicleListEntry", CGS_ARTIST_FILE, 3107);
                if (lpVehicleListEntry->IsLiveryColour())
                {
                    lBaseCarID = lpVehicleListEntry->GetParentId();
                }
                else
                {
                    lBaseCarID = lAction.maCars.GetItem(liCarIndex);
                }
                lpLiveryData = lpProfile->GetChosenLiveryDataForBaseCar(lBaseCarID);
                if (lpLiveryData != 0)
                {
                    lAction.mHasBeenDrivenBitArray.SetBitToBool(liCarIndex, lpLiveryData->mfDistanceDriven > 0.0f);
                }
            }
            lpOutputActionQueue->AddGameAction(lAction);

            CgsID lPlayerCarModelID =
                mLastActiveRaceCarInterface.GetCarModelId(mLastActiveRaceCarInterface.GetPlayerActiveRaceCarIndex());
            RequestStreamingForVehicleSelection(lpOutputActionQueue, lPlayerCarModelID);
            break;
        }

        case E_EVENT_LANDMARK_VARIABLE_INFO_REQUEST:
        {
            const LandmarkInfoRequestEvent* lpLandmarkInfoRequestEvent =
                reinterpret_cast<const LandmarkInfoRequestEvent*>(lpEvent);

            BrnProgression::Race lRace;
            const u32 luNumRaces =
                mProgressionManager.GetRacesAtLandmark(&lRace, 1, lpLandmarkInfoRequestEvent->mLandmarkIndex, false);
            CGS_ASSERT_AT(luNumRaces == 1,
                       "mProgressionManager.GetRacesAtLandmark( &lRace, 1, lpLandmarkInfoRequestEvent->mLandmarkIndex, false ) == 1", CGS_ARTIST_FILE, 3144);

            LandmarkInfoResponseAction lAction;
            lAction.mLandmarkVariableInfo.Construct(&lRace, 0);

            lpOutputActionQueue->AddGameAction(lAction);
            break;
        }

        case E_EVENT_PROGRESSION_PROFILE_LOADED:
            OnProfileLoaded(lpOutput, lpOutputActionQueue);
            break;

        case E_EVENT_RESET_PROFILE_REQUEST:
            mProgressionManager.GetProfile()->Construct();
            SendSetupPlayerCarEvent(lpOutputActionQueue);
            SendSetUpAllEventStartsMessage(lpOutput);
            if (mCarSelectManager.IsInJunkyard())
            {
                mCarSelectManager.ForceExitJunkyard(lpOutputActionQueue, false);
            }
            break;

        case E_EVENT_CHANGE_WORLD_REGION:
        {
            const WorldRegionChangeEvent* lpWorldRegionChangeEvent =
                reinterpret_cast<const WorldRegionChangeEvent*>(lpEvent);

            GetImageManager()->HandleWorldRegionChangeEvent(lpWorldRegionChangeEvent);

            // The event's region goes out verbatim as action 112.
            WorldRegionChangeAction lWorldRegionChangeAction;
            lWorldRegionChangeAction.mNewWorldRegion = lpWorldRegionChangeEvent->mNewWorldRegion;
            lpOutputActionQueue->AddGameAction(lWorldRegionChangeAction);

            // The rich-presence manager publishes the new district on its next update.
            GetRichPresenceManager()->OnDistrictChange(lpWorldRegionChangeEvent->mNewWorldRegion.GetDistrict());
            break;
        }

        case E_EVENT_PLAYER_ROUTE_UPDATED:
        {
            const UpdateGuiRouteAction lUpdateGuiRouteAction;
            lpOutputActionQueue->AddGameAction(lUpdateGuiRouteAction);
            break;
        }

        case E_EVENT_CRASHNAV_STATE_CHANGED:
        {
            const CrashNavStateChangedEvent* lpCrashNavEvent =
                reinterpret_cast<const CrashNavStateChangedEvent*>(lpEvent);
            if (lpCrashNavEvent->mbActivated)
            {
                RequestPause(E_PAUSE_GUI_CRASHNAV, lpOutputActionQueue, false, false);
            }
            else
            {
                RequestUnpause(E_PAUSE_GUI_CRASHNAV, lpOutputActionQueue);
            }
            break;
        }

        case E_EVENT_CARSELECT_STATE_CHANGED:
        {
            const CarSelectStateChangedEvent* lpCarSelectEvent =
                reinterpret_cast<const CarSelectStateChangedEvent*>(lpEvent);

            if (lpCarSelectEvent->meCarSelectType == E_CAR_SELECT_TYPE_JUNKYARD)
            {
                CGS_ASSERT_AT(mCarSelectManager.IsInJunkyard(), "mCarSelectManager.IsInJunkyard()", CGS_ARTIST_FILE, 3222);
                switch (lpCarSelectEvent->meState)
                {
                case E_CAR_SELECT_STATE_MODEL:
                    mCarSelectManager.StartCarSelectState(lpOutputActionQueue);
                    break;
                case E_CAR_SELECT_STATE_LIVERY:
                    mCarSelectManager.EnterModification(lpOutputActionQueue);
                    break;
                case E_CAR_SELECT_STATE_EXIT:
                    mCarSelectManager.ExitJunkyard(lpOutputActionQueue);
                    break;
                default:
                    CGS_FAIL_STREAM_AT("Unhandled enumeration", CGS_ARTIST_FILE, 3245);
                    break;
                }
            }
            else if (lpCarSelectEvent->meCarSelectType == E_CAR_SELECT_TYPE_ONLINE_EVENT_START)
            {
                CGS_ASSERT_AT(mOnlineCarSelectManager.IsInOnlineCarSelect(), "mOnlineCarSelectManager.IsInOnlineCarSelect()", CGS_ARTIST_FILE, 3252);
                switch (lpCarSelectEvent->meState)
                {
                case E_CAR_SELECT_STATE_MODEL:
                    if (!mOnlineCarSelectManager.GetHostChoiceAndNotHost())
                    {
                        mOnlineCarSelectManager.StartCarSelectState(lpOutputActionQueue);
                    }
                    break;
                case E_CAR_SELECT_STATE_LIVERY:
                    CGS_ASSERT_AT(mOnlineCarSelectManager.GetHostChoiceAndNotHost() == false,
                               "mOnlineCarSelectManager.GetHostChoiceAndNotHost() == false", CGS_ARTIST_FILE, 3266);
                    mOnlineCarSelectManager.EnterModification(lpOutputActionQueue);
                    break;
                case E_CAR_SELECT_STATE_WAIT_FOR_HOST:
                    mOnlineCarSelectManager.EnterWaitForHost(lpOutputActionQueue);
                    break;
                case E_CAR_SELECT_STATE_ACCEPT_CAR:
                    if (!mOnlineCarSelectManager.GetHostChoiceAndNotHost())
                    {
                        CGS_ASSERT_AT(!mOnlineCarSelectManager.IsWaitingForStreaming(),
                                   "!mOnlineCarSelectManager.IsWaitingForStreaming()", CGS_ARTIST_FILE, 3281);
                        mOnlineCarSelectManager.SubmitFinalCarSelection(lpOutputActionQueue);
                    }
                    break;
                case E_CAR_SELECT_STATE_EXIT:
                    mOnlineCarSelectManager.ExitOnlineCarSelect(lpOutputActionQueue);
                    break;
                default:
                    CGS_FAIL_STREAM_AT("Unhandled enumeration", CGS_ARTIST_FILE, 3295);
                    break;
                }
            }
            else
            {
                CGS_FAIL_AT("Invalid Car Select Type\n", CGS_ARTIST_FILE, 3302);
            }
            break;
        }

        case E_EVENT_REGION_FROM_POSITION_REQUEST:
        {
            const RegionFromPositionRequestEvent* lpRequestRegionFromPositionEvent =
                reinterpret_cast<const RegionFromPositionRequestEvent*>(lpEvent);
            RegionFromPositionResponseAction lAction;
            const CgsWorld::WorldMap2D* lpWorldMap = GetDistrictMap();
            u8 luValue = lpWorldMap->GetValue(lpRequestRegionFromPositionEvent->mPosition);
            if (luValue == CgsWorld::KU_INVALID_WORLD_MAP_VALUE)
            {
                luValue = BrnWorld::E_DISTRICT_INVALID;
            }
            lAction.mWorldRegion.Construct(static_cast<BrnWorld::EDistrict>(luValue));
            lpOutputActionQueue->AddGameAction(lAction);
            break;
        }

        case E_EVENT_PLAYER_PAUSE_STATE_CHANGED:
        {
            const PlayerPauseStateChangedEvent* lpPlayerPauseEvent =
                reinterpret_cast<const PlayerPauseStateChangedEvent*>(lpEvent);
            if (lpPlayerPauseEvent->mbActivated)
            {
                RequestPause(E_PAUSE_PLAYER, lpOutputActionQueue, lpPlayerPauseEvent->mbStalled, lpPlayerPauseEvent->mbWasStalled);
            }
            else
            {
                RequestUnpause(E_PAUSE_PLAYER, lpOutputActionQueue);
            }
            break;
        }

        case E_EVENT_TRAINING_PAUSE_STATE_CHANGED:
        {
            const TrainingPauseStateChangedEvent* lpTrainingPauseEvent =
                reinterpret_cast<const TrainingPauseStateChangedEvent*>(lpEvent);
            if (lpTrainingPauseEvent->mbActivated)
            {
                RequestPause(E_PAUSE_GAME_TRAINING, lpOutputActionQueue, false, false);
            }
            else
            {
                RequestUnpause(E_PAUSE_GAME_TRAINING, lpOutputActionQueue);
            }
            break;
        }

        case E_EVENT_CONTROLLER_DISCONNECTED:
        {
            const ControllerDisconnectedEvent* lpControllerDisconnectedEvent =
                reinterpret_cast<const ControllerDisconnectedEvent*>(lpEvent);
            if (lpControllerDisconnectedEvent->mbDisconnected)
            {
                RequestPause(E_PAUSE_CONTROLLER_DISCONNECTED, lpOutputActionQueue, false, false);
            }
            else
            {
                RequestUnpause(E_PAUSE_CONTROLLER_DISCONNECTED, lpOutputActionQueue);
            }
            break;
        }

        case E_EVENT_ENTER_REPLAY:
            RequestPause(E_PAUSE_PLAYING_REPLAY, lpOutputActionQueue, false, false);
            break;

        case E_EVENT_LEAVE_REPLAY:
            RequestUnpause(E_PAUSE_PLAYING_REPLAY, lpOutputActionQueue);
            break;

        case E_EVENT_REMOTE_PLAYER_DISCONNECTED:
        {
            const RemotePlayerDisconnectedEvent* lpPlayerDisconnectedEvent =
                reinterpret_cast<const RemotePlayerDisconnectedEvent*>(lpEvent);
            CGS_ASSERT_AT(lpPlayerDisconnectedEvent, "lpEvent", CGS_ARTIST_FILE, 3409);
            CGS_ASSERT_AT(lpPlayerDisconnectedEvent->mNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
                       "lpPlayerDisconnectedEvent->GetNetworkPlayerID() != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 3410);

            const ::EActiveRaceCarIndex leActiveRaceCarIndex =
                GetActiveRaceCarIndex(lpPlayerDisconnectedEvent->mNetworkPlayerID);
            if (leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                RemotePlayerDisconnectedAction lPlayerDisconnectedAction;
                lPlayerDisconnectedAction.SetNetworkPlayerID(lpPlayerDisconnectedEvent->mNetworkPlayerID);
                lPlayerDisconnectedAction.SetActiveRaceCarIndex(leActiveRaceCarIndex);
                lpOutputActionQueue->AddGameAction(lPlayerDisconnectedAction);
            }

            mModeManager.NetworkPlayerRemoved(lpPlayerDisconnectedEvent->mNetworkPlayerID, lpOutputActionQueue,
                                              lpInput->GetPlayerStatusInterface()->GetLocalPlayerIsHost());
            mModeManager.SetPlayerDisconnected(lpPlayerDisconnectedEvent->mNetworkPlayerID,
                                               &mLastActiveRaceCarInterface, lpOutputActionQueue);
            mModeManager.GetScoringSystem()->ClearPlayersBurnoutSkillzData(lpPlayerDisconnectedEvent->mNetworkPlayerID);
            break;
        }

        case E_EVENT_LOCAL_PLAYER_CONNECTED:
        {
            const LocalPlayerConnectedEvent* lpPlayerConnectedEvent =
                reinterpret_cast<const LocalPlayerConnectedEvent*>(lpEvent);
            CGS_ASSERT_AT(lpPlayerConnectedEvent, "lpPlayerConnectedEvent", CGS_ARTIST_FILE, 3438);

            mLocalPlayerNetworkID = lpPlayerConnectedEvent->mNetworkPlayerID;
            CGS_ASSERT_AT(mLocalPlayerNetworkID != CgsNetwork::K_INVALID_PLAYER_ID,
                       "mLocalPlayerNetworkID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 3442);
            break;
        }

        case E_EVENT_LOCAL_PLAYER_DISCONNECTED:
        {
            mModeManager.SetAbortedDueToDisconnect();

            if (IsOnlineFreeBurnLobby(mModeManager.GetCurrentGameModeType()))
            {
                if (mOnlineCarSelectManager.IsInOnlineCarSelect())
                {
                    mOnlineCarSelectManager.ExitOnlineCarSelect(lpOutputActionQueue);

                    // Back into the free-burn car (the default car when the manager holds none).
                    ChangePlayerCarEvent lChangePlayerCarEvent;
                    lChangePlayerCarEvent.mbResetPlayerCamera = false;
                    CgsID lFreeburnCarId = mOnlineCarSelectManager.GetFreeburnCarId();
                    if (lFreeburnCarId == 0)
                    {
                        lFreeburnCarId = CgsIDCompress("PUSMC01");
                    }
                    lChangePlayerCarEvent.mCarModelId        = lFreeburnCarId;
                    lChangePlayerCarEvent.mWheelModelId      = 0;
                    lChangePlayerCarEvent.mbKeepResetSection = true;
                    HandleChangePlayerCarEvent(&lChangePlayerCarEvent, lpOutputActionQueue);
                }

                mModeManager.UserCancelCurrentMode();
                OnPlayerCarChange(mCurrentCarId, mCurrentWheelId, lpOutputActionQueue, true);
            }

            if (mModeManager.IsOnlineGameMode() && mbWaitingForStreaming)
            {
                mModeManager.UserCancelCurrentMode();
            }

            NotifyDirectorLocalPlayerDisconnectedAction lNotifyDirectorLocalPlayerDisconnectedAction;
            lpOutputActionQueue->AddGameAction(lNotifyDirectorLocalPlayerDisconnectedAction);

            mModeManager.LocalPlayerDisconnected(lpOutputActionQueue);
            mLocalPlayerNetworkID = CgsNetwork::K_INVALID_PLAYER_ID;

            CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_FILE, 3496);
            CGS_ASSERT_AT(lpOutput->GetFrameRateTypeRequestInterface(), "lpOutput->GetFrameRateTypeRequestInterface()", CGS_ARTIST_FILE, 3497);
            {
                lpOutput->GetFrameRateTypeRequestInterface()->RequestFrameRateTypeChange(
                    CgsSystem::E_FRAMERATEMANAGER_MULTIPLE_CAPPED);
            }
            break;
        }

        case E_EVENT_LOCAL_PLAYER_LEFT_LOBBY:
        {
            GetRichPresenceManager()->LocalPlayerLeftLobby();

            if (IsOnlineFreeBurnLobby(mModeManager.GetCurrentGameModeType()))
            {
                mModeManager.UserCancelCurrentMode();
            }

            mProgressionManager.RequestUpdateRivals();
            mRoadRulesManager.SetRoadRulesMode(lpOutput, false);
            mModeManager.CancelFreeburnChallenge(lpOutputActionQueue);
            OnPlayerCarChange(mCurrentCarId, mCurrentWheelId, lpOutputActionQueue, true);
            mModeManager.GetScoringSystem()->ClearAllBurnoutSkillzData();
            break;
        }

        case E_EVENT_RIVAL_UPDATE_REQUESTED:
            mProgressionManager.RequestUpdateRivals();
            break;

        case E_EVENT_PREPARE_FOR_ONLINE:
            OnEnterOnline(lpOutput, lpOutputActionQueue);
            break;

        case E_EVENT_PAYBACK_TRIGGERABLE:
            mPaybackManager.ProcessPaybackTriggerableEvent();
            break;

        case E_EVENT_ONLINE_GAME_PARAMS_CHANGED:
        {
            const OnlineGameParamsChanged* lpGameParamEvent =
                reinterpret_cast<const OnlineGameParamsChanged*>(lpEvent);
            CGS_ASSERT_AT(lpGameParamEvent, "lpGameParamEvent", CGS_ARTIST_FILE, 3548);

            GetRichPresenceManager()->GameParametersChanged(lpGameParamEvent->meGameMode, lpGameParamEvent->mbIsRanked);
            break;
        }

        case E_CAR_CONTROL_CHANGE_REQUEST:
        {
            const CarControlChangeRequestEvent* lpControlChangeEvent =
                reinterpret_cast<const CarControlChangeRequestEvent*>(lpEvent);
            CGS_ASSERT_AT(lpControlChangeEvent, "lpControlChangeEvent", CGS_ARTIST_FILE, 3559);

            if (lpControlChangeEvent->mbPlayerShouldHaveControl)
            {
                SetControllerState(E_CONTROLLERSTATE_ACTIVE_GAME_MODE_STATE);
            }
            else
            {
                SetControllerState(E_CONTROLLERSTATE_INACTIVE_GAME_MODE_STATE);
            }
            break;
        }

        case E_EVENT_GUI_AWARD_SEQUENCE_START:
        {
            // The AI drives the player's car through the award sequence.
            SetPlayerCarDriverAction lSetPlayerCarDriverAction;
            lSetPlayerCarDriverAction.meCarControl  = BrnWorld::E_CAR_CONTROL_AI_MODULE;
            lSetPlayerCarDriverAction.mbIsDriveThru = false;
            lpOutputActionQueue->AddGameAction(lSetPlayerCarDriverAction);

            AwardSequenceStartAction lAwardSequenceStartAction;
            lpOutputActionQueue->AddGameAction(lAwardSequenceStartAction);
            break;
        }

        case E_EVENT_GUI_AWARD_SEQUENCE_END:
        {
            // The player gets the car back.
            SetPlayerCarDriverAction lSetPlayerCarDriverAction;
            lSetPlayerCarDriverAction.meCarControl  = BrnWorld::E_CAR_CONTROL_ENTITY_MODULE;
            lSetPlayerCarDriverAction.mbIsDriveThru = false;
            lpOutputActionQueue->AddGameAction(lSetPlayerCarDriverAction);

            AwardSequenceEndAction lAwardSequenceEndAction;
            lpOutputActionQueue->AddGameAction(lAwardSequenceEndAction);
            break;
        }

        case E_EVENT_CAR_UNLOCK_TICKER_CLOSED:
            mCarSelectManager.OnCarUnlockTickerComplete();
            break;

        case E_EVENT_PLAYER_RESET_ON_TRACK:
        {
            PlayerResetOnTrackAction lResetAction;
            lpOutputActionQueue->AddGameAction(lResetAction);
            mStuntManager.ClearActiveJump();
            break;
        }

        case E_EVENT_TRIGGER_CRASH_BREAKER:
        {
            const TriggerCrashBreakerEvent* lpCrashBreakerEvent =
                reinterpret_cast<const TriggerCrashBreakerEvent*>(lpEvent);
            TriggerCrashBreakerAction lCrashBreakerGameAction;
            lCrashBreakerGameAction.mPosition        = lpCrashBreakerEvent->mPosition;
            lCrashBreakerGameAction.meRaceCarIndex   = lpCrashBreakerEvent->meRaceCarIndex;
            lCrashBreakerGameAction.mfNormMagnitude  = lpCrashBreakerEvent->mfNormMagnitude;
            lCrashBreakerGameAction.mfTimeUntilStart = lpCrashBreakerEvent->mfTimeUntilStart;
            lCrashBreakerGameAction.mfDurationTime   = lpCrashBreakerEvent->mfDurationTime;
            lpOutputActionQueue->AddGameAction(lCrashBreakerGameAction);
            mModeManager.GetScoringSystem()->GetCrashScorer()->DealWithCrashbreakerRequest(lpCrashBreakerEvent);
            break;
        }

        case E_EVENT_CANCEL_CRASH_BREAKER:
        {
            const CancelCrashBreakerEvent* lpCancelCrashBreakerEvent =
                reinterpret_cast<const CancelCrashBreakerEvent*>(lpEvent);
            CancelCrashBreakerAction lCrashBreakerGameAction;
            lCrashBreakerGameAction.meRaceCarIndex = lpCancelCrashBreakerEvent->meRaceCarIndex;
            lpOutputActionQueue->AddGameAction(lCrashBreakerGameAction);
            break;
        }

        case E_EVENT_PICKUP:
            mModeManager.GetScoringSystem()->GetCrashScorer()->DealWithPickup(
                reinterpret_cast<const PickupEvent*>(lpEvent));
            break;

        case E_EVENT_VEHICLE_LEAPT:
        {
            const VehicleLeaptEvent* lpLeapEvent = reinterpret_cast<const VehicleLeaptEvent*>(lpEvent);
            CrashModeScoring* lpCrashScorer = mModeManager.GetScoringSystem()->GetCrashScorer();
            lpCrashScorer->DealWithVehicleLeaping(lpLeapEvent);

            VehicleLeaptAction lVehicleLeaptAction;
            lpOutputActionQueue->AddGameAction(lVehicleLeaptAction);
            break;
        }

        case E_EVENT_ENTER_NEW_ROAD:
        {
            const EnterNewRoadEvent* lpEnterRoadEvent =
                reinterpret_cast<const EnterNewRoadEvent*>(lpEvent);
            EnterNewRoadAction lEnterRoadAction;
            lEnterRoadAction.mbIsJunction = lpEnterRoadEvent->mbIsJunction;
            lpOutputActionQueue->AddGameAction(lEnterRoadAction);
            break;
        }

        case E_EVENT_JUST_BOUNCED:
        {
            const JustBouncedEvent* lpBounceEvent =
                reinterpret_cast<const JustBouncedEvent*>(lpEvent);

            JustBouncedAction lBouncyBouncy;   // +0x24..+0x2F are never written
            lBouncyBouncy.miEventWord0           = lpBounceEvent->miBounceChain;
            lBouncyBouncy.mbFromStationary       = lpBounceEvent->mbFromStationary;
            lBouncyBouncy.mbOnCar                = lpBounceEvent->mbOnCar;
            lBouncyBouncy.mbBoostedBounce        = lpBounceEvent->mbBoostedBounce;
            lBouncyBouncy.mbGoodImpact           = lpBounceEvent->mbGoodImpact;
            lBouncyBouncy.miCurrentComboCount    = mModeManager.GetScoringSystem()->GetCrashScorer()->GetCurrentComboCount();
            lBouncyBouncy.miTotalVehiclesCrashed = mModeManager.GetScoringSystem()->GetCrashScorer()->GetNumCarsCrashed();
            lBouncyBouncy.miEventWord2           = static_cast<s32>(static_cast<u32>(lpBounceEvent->midImpactEntityId));
            lBouncyBouncy.mContactPoint          = lpBounceEvent->mContactPoint;
            lpOutputActionQueue->AddGameAction(lBouncyBouncy);

            // The three arguments are read back from the posted record.
            CgsSceneManager::EntityId lImpactEntityId;
            lImpactEntityId = static_cast<u32>(lBouncyBouncy.miEventWord2);
            mModeManager.GetScoringSystem()->GetCrashScorer()->DealWithPlayerBounced(lBouncyBouncy.mbOnCar, lBouncyBouncy.mbGoodImpact, lImpactEntityId);
            break;
        }

        case E_EVENT_JUST_APPLIED_EXTRA_SPIN:
        {
            JustAppliedExtraSpinAction lSpinAction;
            lpOutputActionQueue->AddGameAction(lSpinAction);
            break;
        }

        case E_EVENT_POWER_PARK_RESULT:
        {
            const PowerParkResultEvent* lpPowerParkEvent =
                reinterpret_cast<const PowerParkResultEvent*>(lpEvent);
            if (lpPowerParkEvent->meOutcome == BrnWorld::E_PPO_SUCCESS)
            {
                CGS_ASSERT_AT(IsOnlineGameMode() || lpPowerParkEvent->miOtherPlayersInvolved == 0,
                           "IsOnlineGameMode() || lpPowerParkEvent->miOtherPlayersInvolved == 0", CGS_ARTIST_FILE, 3726);
                mProgressionManager.OnPowerParkResult(lpPowerParkEvent->miOverallRating,
                                                      lpPowerParkEvent->miOtherPlayersInvolved >= 2);
                mModeManager.ProcessEvent(E_EVENT_POWER_PARK_RESULT, lpEvent, mfSimTimeStep);
                mAchievementManager.OnPowerParking(lpPowerParkEvent->miOverallRating);
            }

            PowerParkResultAction lPowerParkAction;
            lPowerParkAction.meOutcome       = static_cast<BrnWorld::EPowerParkOutcome>(lpPowerParkEvent->meOutcome);
            lPowerParkAction.miOverallRating = lpPowerParkEvent->miOverallRating;
            lpOutputActionQueue->AddGameAction(lPowerParkAction);
            break;
        }

        case E_EVENT_AFTERTOUCH:
        {
            const AftertouchEvent* lpAftertouchEvent =
                reinterpret_cast<const AftertouchEvent*>(lpEvent);
            AftertouchAction lAftertouchGameAction;
            lAftertouchGameAction.meRaceCarIndex       = lpAftertouchEvent->meRaceCarIndex;
            lAftertouchGameAction.mfForwardAftertouch  = lpAftertouchEvent->mfForwardAftertouch;
            lAftertouchGameAction.mfSidewaysAftertouch = lpAftertouchEvent->mfSidewaysAftertouch;
            lpOutputActionQueue->AddGameAction(lAftertouchGameAction);
            break;
        }

        case E_EVENT_ROAD_RULE_DATA_REQUEST:
            mRoadRulesManager.OnRoadRulesDataRequest(
                reinterpret_cast<const RoadRulesDataRequestEvent*>(lpEvent)->mRoadId, lpOutputActionQueue);
            break;

        case 104:
        {
            const EventDataRequestEvent* lpEventDataRequest =
                reinterpret_cast<const EventDataRequestEvent*>(lpEvent);
            CGS_ASSERT_AT(lpEventDataRequest, "lpEventDataRequest", CGS_ARTIST_FILE, 3775);

            CGS_ASSERT_AT(mProgressionManager.GetProfile() != 0, "mProgressionManager.GetProfile()", CGS_ARTIST_FILE, 3778);

            const TargetEventScore* lpTargetEventScore =
                mProgressionManager.GetProfile()->GetTargetEvent(lpEventDataRequest->mEventId);
            if (lpTargetEventScore != 0)
            {
                TargetEventDataResponse lResponse;
                lResponse.mEventId = lpTargetEventScore->mEventId;
                lResponse.miScore  = lpTargetEventScore->miScore;
                // The record head opens with the holder's name.
                lResponse.mPlayerName.Construct(reinterpret_cast<const char*>(&lpTargetEventScore->mHead));

                CGS_ASSERT_AT(lpOutputActionQueue, "lpOutputActionQueue", CGS_ARTIST_FILE, 3791);
                lpOutputActionQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lResponse),
                                              TargetEventDataResponse::KI_GAME_ACTION_TYPE, sizeof(lResponse));
            }
            break;
        }

        case E_EVENT_ALL_RIVALRY_DATA_REQUEST:
            SendAllRivalryData(lpOutputActionQueue);
            break;

        case E_EVENT_ONE_RIVALRY_DATA_REQUEST:
        {
            const RivalriesOneDataRequestEvent* lpRivalRequest =
                reinterpret_cast<const RivalriesOneDataRequestEvent*>(lpEvent);

            CGS_ASSERT_AT(mProgressionManager.GetProgressionData(), "mProgressionManager.GetProgressionData()", CGS_ARTIST_FILE, 3811);
            CGS_ASSERT_AT(mProgressionManager.GetProfile() != 0, "mProgressionManager.GetProfile()", CGS_ARTIST_FILE, 3812);

            const BrnProgression::Rival* lpCurrentRival =
                mProgressionManager.GetProgressionData()->FindRival(lpRivalRequest->mRivalID);
            CGS_ASSERT_STREAM_AT(lpCurrentRival != 0, "GS: Rival with ID " << lpRivalRequest->mRivalID << " does not exist! \n", CGS_ARTIST_FILE, 3815);

            RivalryOneInDepthAction lRivalInfo;
            lRivalInfo.mId           = lpCurrentRival->GetId();
            lRivalInfo.mCarId        = lpCurrentRival->GetCarId();
            lRivalInfo.meCountyIndex = BrnWorld::WorldRegion::DistrictToCounty(lpCurrentRival->GetDistrict());

            const BrnProgression::RivalData* lpCurrentRivalData = mProgressionManager.GetProfile()->FindRival(lpRivalRequest->mRivalID);
            if (lpCurrentRivalData == 0)
            {
                lRivalInfo.miRaceWins       = 0;
                lRivalInfo.miProgressStatus = 0;
            }
            else
            {
                lRivalInfo.miRaceWins = lpCurrentRivalData->miEventCount;
                const f32 lfPercentageProgression =
                    (lpCurrentRivalData->meState == BrnProgression::RivalData::E_STATE_BEATEN) ? 100.0f : 0.0f;
                lRivalInfo.miProgressStatus = static_cast<s8>(static_cast<s32>(lfPercentageProgression));
            }

            lpOutputActionQueue->AddGameAction(lRivalInfo);
            break;
        }

        case E_EVENT_ONLINE_COLLECTABLE:
        {
            const OnlineNetworkPlayerCollectableEvent* lpCollectableEvent =
                reinterpret_cast<const OnlineNetworkPlayerCollectableEvent*>(lpEvent);
            CGS_ASSERT_AT(lpCollectableEvent, "lpCollectableEvent", CGS_ARTIST_FILE, 3858);

            // Only a collectable the local player still lacks is passed on, on the output buffer's queue.
            if (!mProgressionManager.GetProfile()->IsStuntElementDone(lpCollectableEvent->meType, lpCollectableEvent->mID))
            {
                OnlineNetworkPlayerCollectableAction lCollectableAction;
                lCollectableAction.mNetworkPlayerID = lpCollectableEvent->mNetworkPlayerID;
                lCollectableAction.mID              = lpCollectableEvent->mID;
                lCollectableAction.meType           = lpCollectableEvent->meType;
                lpOutput->GetGameActionQueue()->AddGameAction(lCollectableAction);
            }
            break;
        }

        case E_EVENT_ONLINE_IMAGE_RECEIVED:
            GetMugshotManager()->ProcessImageReceivedEvent(reinterpret_cast<const OnlineImageReceivedEvent*>(lpEvent));
            break;

        case E_EVENT_ONLINE_CAPTURE_WINNER_PHOTO_FINISH:
            GetMugshotManager()->ProcessOnlineWin(lpOutput);
            break;

        case E_EVENT_IMAGE_TO_SAVE:
            GetImageManager()->HandleImageSaveEvent(reinterpret_cast<const ImageToSaveEvent*>(lpEvent), lpOutput,
                                                    mModeManager.IsInPostEvent());
            break;

        case E_EVENT_IMAGE_FILES_SAVED:
            GetImageManager()->HandleImageFilesSavedEvent(reinterpret_cast<const ImageFilesSavedEvent*>(lpEvent));
            break;

        case E_EVENT_IMAGE_GALLERY_REQUEST:
            GetImageManager()->HandleImageGalleryRequest(reinterpret_cast<const ImageGalleryRequestEvent*>(lpEvent),
                                                         lpOutput);
            break;

        case E_EVENT_IMAGE_GALLERY_COUNT_REQUEST:
            GetImageManager()->HandleImageGalleryCountRequest(
                reinterpret_cast<const ImageGalleryCountRequestEvent*>(lpEvent), lpOutput);
            break;

        case E_EVENT_IMAGE_GALLERY_DATA_REQUEST:
            GetImageManager()->HandleImageGalleryDataRequest(
                reinterpret_cast<const ImageGalleryDataRequestEvent*>(lpEvent), lpOutput);
            break;

        case E_EVENT_ROAD_RULE_INTERACTION_CHANGE:
            mRoadRulesManager.SetSwitchingActive(
                reinterpret_cast<const RoadRuleInteractionChangeEvent*>(lpEvent)->mbSwitchRoadRulesEnabled);
            break;

        case E_EVENT_ROAD_RULE_MODE_SWITCH:
            mRoadRulesManager.SetRoadRulesMode(
                lpOutput, reinterpret_cast<const RoadRuleModeSwitchEvent*>(lpEvent)->mbIsOnline);
            break;

        case E_EVENT_BURNING_HOME_RUN_SWITCHED_RUNNER:
        {
            const BurningHomeRunSwitchRunnerEvent* lpSwitchedRunnerEvent =
                reinterpret_cast<const BurningHomeRunSwitchRunnerEvent*>(lpEvent);
            CGS_ASSERT_AT(lpSwitchedRunnerEvent, "lpSwitchedRunnerEvent", CGS_ARTIST_FILE, 3942);
            mModeManager.HandleBurningHomeRunRunnerSwitch(lpSwitchedRunnerEvent, lpOutput);
            break;
        }

        case E_EVENT_ONLINE_ROAD_RULES_CONNECT_INFO:
        {
            const OnlineRoadRulesConnectInfoEvent* lpRRConnectedOnlineEvent =
                reinterpret_cast<const OnlineRoadRulesConnectInfoEvent*>(lpEvent);
            CGS_ASSERT_AT(lpRRConnectedOnlineEvent, "lpRRConnectedOnlineEvent", CGS_ARTIST_FILE, 3953);
            mStreetManager.ProcessConnectedOnlineEvent(lpOutput, lpRRConnectedOnlineEvent);
            break;
        }

        case E_EVENT_ROAD_RULE_ROAD_SCORE_REQUEST:
            mStreetManager.ProcessScoreRequestEvent(
                lpOutput, reinterpret_cast<const RoadRulesScoreRequestEvent*>(lpEvent));
            break;

        case E_EVENT_IMAGE_FILES_LOADED:
            GetImageManager()->HandleImageFilesLoadedEvent(reinterpret_cast<const ImageFilesLoadedEvent*>(lpEvent),
                                                           lpOutput);
            break;

        case E_EVENT_ONLINE_NEW_BURNOUT_SKILLZ:
        {
            const NewRemoteBurnoutSkillzEvent* lpBurnoutSkillzEvent =
                reinterpret_cast<const NewRemoteBurnoutSkillzEvent*>(lpEvent);
            CGS_ASSERT_AT(lpBurnoutSkillzEvent, "lpBurnoutSkillzEvent", CGS_ARTIST_FILE, 3982);

            mModeManager.GetScoringSystem()->SetBurnoutSkillzData(lpBurnoutSkillzEvent->mPlayerID,
                                                                  &lpBurnoutSkillzEvent->mNewSkillzData);
            break;
        }

        case E_EVENT_SHOWTIME_UPDATE:
        {
            const ShowtimeUpdateEvent* lpShowtimeUpdateEvent =
                reinterpret_cast<const ShowtimeUpdateEvent*>(lpEvent);
            CGS_ASSERT_AT(lpShowtimeUpdateEvent, "lpShowtimeUpdateEvent", CGS_ARTIST_FILE, 3995);

            // A player with no active race car is skipped.
            if (GetActiveRaceCarIndex(lpShowtimeUpdateEvent->mPlayerID) == ::E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                break;
            }
            CGS_ASSERT_AT(GetActiveRaceCarIndex(lpShowtimeUpdateEvent->mPlayerID) != ::E_ACTIVE_RACE_CAR_INDEX_COUNT,
                       "GetActiveRaceCarIndex(lpShowtimeUpdateEvent->mPlayerID) != E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 3999);

            ShowtimeUpdateAction lShowtimeUpdateAction;
            lShowtimeUpdateAction.mNetworkPlayerID      = lpShowtimeUpdateEvent->mPlayerID;
            lShowtimeUpdateAction.meActiveRaceCarIndex  = GetActiveRaceCarIndex(lpShowtimeUpdateEvent->mPlayerID);
            lShowtimeUpdateAction.miShowtimeScore       = lpShowtimeUpdateEvent->miShowtimeScore;
            lpOutput->GetGameActionQueue()->AddGameAction(lShowtimeUpdateAction);
            break;
        }

        case E_EVENT_SHOWTIME_MODE_SWITCH:
        {
            const ShowtimeModeSwitchEvent* lpShowtimeModeSwitchEvent =
                reinterpret_cast<const ShowtimeModeSwitchEvent*>(lpEvent);
            CGS_ASSERT_AT(lpShowtimeModeSwitchEvent, "lpShowtimeModeSwitchEvent", CGS_ARTIST_FILE, 4017);

            if (GetActiveRaceCarIndex(lpShowtimeModeSwitchEvent->mPlayerID) == ::E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                break;
            }
            CGS_ASSERT_AT(GetActiveRaceCarIndex(lpShowtimeModeSwitchEvent->mPlayerID) != ::E_ACTIVE_RACE_CAR_INDEX_COUNT,
                       "GetActiveRaceCarIndex(lpShowtimeModeSwitchEvent->mPlayerID) != E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 4021);

            ShowtimeModeSwitchAction lShowtimeModeSwitchAction;   // +0x0D..+0x0F are never written
            lShowtimeModeSwitchAction.mNetworkPlayerID      = lpShowtimeModeSwitchEvent->mPlayerID;
            lShowtimeModeSwitchAction.meActiveRaceCarIndex  = GetActiveRaceCarIndex(lpShowtimeModeSwitchEvent->mPlayerID);
            lShowtimeModeSwitchAction.miFinalShowtimeScore  = lpShowtimeModeSwitchEvent->miFinalScore;
            lShowtimeModeSwitchAction.mbEnteringShowtime    = lpShowtimeModeSwitchEvent->mbEnteringShowtime;
            lpOutput->GetGameActionQueue()->AddGameAction(lShowtimeModeSwitchAction);

            // The GUI twin carries the same four fields, copied from the action.
            BrnGui::GuiShowtimeModeSwitch lShowtimeModeSwitch;
            lShowtimeModeSwitch.mNetworkPlayerID      = lShowtimeModeSwitchAction.mNetworkPlayerID;
            lShowtimeModeSwitch.meActiveRaceCarIndex  = lShowtimeModeSwitchAction.meActiveRaceCarIndex;
            lShowtimeModeSwitch.miFinalShowtimeScore  = lShowtimeModeSwitchAction.miFinalShowtimeScore;
            lShowtimeModeSwitch.mbEnteringShowtime    = lShowtimeModeSwitchAction.mbEnteringShowtime;
            lpOutput->GetGuiEventQueue()->AddGuiEvent(lShowtimeModeSwitch);
            break;
        }

        case E_EVENT_SHOWTIME_BOUNCE_PROMPT:
        {
            const ShowtimeBouncePromptEvent* lpPromptEvent =
                reinterpret_cast<const ShowtimeBouncePromptEvent*>(lpEvent);

            BrnGui::GuiShowtimeBouncePrompt lGuiPrompt;
            lGuiPrompt.mbPromptNeeded = lpPromptEvent->mbPromptNeeded;
            lpOutput->GetGuiEventQueue()->AddGuiEvent(lGuiPrompt);
            break;
        }

        case E_EVENT_RACE_CAR_DRIVING_IN_CRASH:
        {
            const RaceCarDrivingInCrashEvent* lpCarDrivingInCrashEvent =
                reinterpret_cast<const RaceCarDrivingInCrashEvent*>(lpEvent);
            ResetRaceCarCrashingAction lResetCarAction;
            lResetCarAction.meActiveRaceCarIndex = lpCarDrivingInCrashEvent->meActiveRaceCarIndex;
            lpOutputActionQueue->AddGameAction(lResetCarAction);
            break;
        }

        case E_EVENT_ONLINE_NEW_HOST:
        {
            const OnlineNewHostEvent* lpHostEvent =
                reinterpret_cast<const OnlineNewHostEvent*>(lpEvent);
            CGS_ASSERT_AT(lpHostEvent, "lpHostEvent", CGS_ARTIST_FILE, 4071);

            mModeManager.HandleNewHostEvent(lpHostEvent, &mLastActiveRaceCarInterface, lpOutput);
            break;
        }

        case E_EVENT_TRAFFIC_CHECKING_CHAIN:
        {
            const TrafficCheckingChainEvent* lpTrafficCheckingEvent =
                reinterpret_cast<const TrafficCheckingChainEvent*>(lpEvent);
            CGS_ASSERT_AT(lpTrafficCheckingEvent, "lpTrafficCheckingEvent", CGS_ARTIST_FILE, 4083);

            // This one goes to the output buffer's own action queue.
            TrafficCheckingChainAction lTrafficCheckAction;
            lTrafficCheckAction.miChainSize = lpTrafficCheckingEvent->miChainSize;
            lpOutput->GetGameActionQueue()->AddGameAction(lTrafficCheckAction);
            break;
        }

        case E_GUI_HAS_STARTED_GAME:
            if (mbWaitingToPutPlayerInJunkyard)
            {
                mCarSelectManager.ReallyEnterJunkyardAtStartOfGame(lpOutputActionQueue);
                CGS_ASSERT_AT(mCachedCarSelectChangedAction.mJunkyardId != 0,
                           "mCachedCarSelectChangedAction.mJunkyardId != kCGSID_NULL", CGS_ARTIST_FILE, 4099);
                lpOutputActionQueue->AddGameAction(mCachedCarSelectChangedAction);
                mbWaitingToPutPlayerInJunkyard = false;
            }
            break;

        case E_EVENT_ONLINE_IMAGE_SEND_ABORTED:
            GetMugshotManager()->ProcessAbortCaptureEvent(reinterpret_cast<const OnlineImageCaptureAbortedEvent*>(lpEvent));
            break;

        case E_EVENT_FREEBURN_CHALLENGE_SELECTED_REMOTELY:
        {
            const FreeburnChallengeSelectedRemotelyEvent* lpSelectedEvent =
                reinterpret_cast<const FreeburnChallengeSelectedRemotelyEvent*>(lpEvent);
            CGS_ASSERT_AT(lpSelectedEvent, "lpSelectedEvent", CGS_ARTIST_FILE, 4119);
            mModeManager.HandleRemoteStartFreeburnChallengeMessage(
                lpSelectedEvent->mChallengeID, lpOutputActionQueue,
                lpInput->GetPlayerStatusInterface()->GetLocalPlayerIsHost());
            break;
        }

        case E_EVENT_FREEBURN_CHALLENGE_TRIGGERED_REMOTELY:
        {
            const FreeburnChallengeTriggeredRemotelyEvent* lpTriggeredEvent =
                reinterpret_cast<const FreeburnChallengeTriggeredRemotelyEvent*>(lpEvent);
            CGS_ASSERT_AT(lpTriggeredEvent, "lpTriggeredEvent", CGS_ARTIST_FILE, 4135);
            mModeManager.HandleRemoteTriggeredFreeburnChallengeMessage(
                lpTriggeredEvent->mChallengeID, lpOutputActionQueue,
                lpInput->GetPlayerStatusInterface()->GetLocalPlayerIsHost());
            break;
        }

        case E_EVENT_TRIGGER_FREEBURN_CHALLENGE:
        {
            mModeManager.TriggerFreeburnChallenge(mModeManager.GetCurrentFreeburnChallengeID(), lpOutputActionQueue,
                                                  lpInput->GetPlayerStatusInterface()->GetLocalPlayerIsHost());
            break;
        }

        case E_EVENT_FREEBURN_CHALLENGE_ENDED:
        {
            const FreeburnChallengeEndedEvent* lpEndEvent =
                reinterpret_cast<const FreeburnChallengeEndedEvent*>(lpEvent);
            CGS_ASSERT_AT(lpEndEvent, "lpEndEvent", CGS_ARTIST_FILE, 4168);
            mModeManager.HandleOnlineEndFreeburnChallengeMessage(
                lpOutputActionQueue, lpEndEvent->meChallengeStatus,
                lpInput->GetPlayerStatusInterface()->GetLocalPlayerIsHost());
            break;
        }

        case E_EVENT_FREEBURN_CHALLENGE_SELECTED:
        {
            const FreeburnChallengeSelectedEvent* lpChallengeSelectedEvent =
                reinterpret_cast<const FreeburnChallengeSelectedEvent*>(lpEvent);
            CGS_ASSERT_AT(lpChallengeSelectedEvent, "lpChallengeSelectedEvent", CGS_ARTIST_FILE, 4184);

            switch (lpChallengeSelectedEvent->meAction)
            {
            case FreeburnChallengeSelectedEvent::E_ACTION_CHOSEN:
                mModeManager.HandleLocalStartFreeburnChallengeMessage(
                    lpChallengeSelectedEvent->mChallengeID, lpOutputActionQueue, &mLastActiveRaceCarInterface,
                    lpInput->GetPlayerStatusInterface()->GetLocalPlayerIsHost(), false);
                mModeManager.TriggerFreeburnChallenge(
                    lpChallengeSelectedEvent->mChallengeID, lpOutputActionQueue,
                    lpInput->GetPlayerStatusInterface()->GetLocalPlayerIsHost());
                break;

            case FreeburnChallengeSelectedEvent::E_ACTION_SHOWN:
                mbFreeburnChallengeSelectorVisible = true;
                mModeManager.HandleLocalStartFreeburnChallengeMessage(
                    lpChallengeSelectedEvent->mChallengeID, lpOutputActionQueue, &mLastActiveRaceCarInterface,
                    lpInput->GetPlayerStatusInterface()->GetLocalPlayerIsHost(), true);
                break;

            case FreeburnChallengeSelectedEvent::E_ACTION_HIDDEN:
                mbFreeburnChallengeSelectorVisible = false;
                break;
            case FreeburnChallengeSelectedEvent::E_ACTION_CANCELED:
                mModeManager.CancelFreeburnChallenge(lpOutputActionQueue);
                break;

            }
            break;
        }

        case E_EVENT_REQUEST_EVERY_PLAYER_COMPLETION_STATUS:
            mModeManager.OutputFreeburnChallengeEveryPlayerStatusEvent(lpOutputActionQueue);
            break;

        case E_EVENT_FREEBURN_CHALLENGE_SUCCESS_UPDATE:
        {
            const FburnChallengeSuccessUpdateEvent* lpSuccessUpdateEvent =
                reinterpret_cast<const FburnChallengeSuccessUpdateEvent*>(lpEvent);
            CGS_ASSERT_AT(lpSuccessUpdateEvent, "lpSuccessUpdateEvent", CGS_ARTIST_FILE, 4246);
            mModeManager.HandleSuccessUpdateEvent(lpInput->GetTimerStatusInterface(), lpSuccessUpdateEvent);
            break;
        }

        case E_EVENT_FREEBURN_CHALLENGE_SUCCESS:
        {
            const FburnChallengeSuccessEvent* lpChallengeSuccessEvent =
                reinterpret_cast<const FburnChallengeSuccessEvent*>(lpEvent);
            CGS_ASSERT_AT(lpChallengeSuccessEvent, "lpChallengeSuccessEvent", CGS_ARTIST_FILE, 4259);
            mModeManager.HandleChallengeSuccessEvent(lpChallengeSuccessEvent);
            break;
        }

        case E_EVENT_ACTIVE_FREEBURN_CHALLENGE:
            mModeManager.ProcessEvent(E_EVENT_ACTIVE_FREEBURN_CHALLENGE, lpEvent, mfSimTimeStep);
            break;

        case E_EVENT_LOADING_SCREEN_LOADED:
            mModeManager.HandleLoadingScreenLoaded(lpOutputActionQueue);
            break;

        case E_EVENT_REMOTE_PLAYER_TRIGGERED_CHECKPOINT:
        {
            const RemotePlayerTriggeredCheckpoint* lpCheckpointTriggerEvent =
                reinterpret_cast<const RemotePlayerTriggeredCheckpoint*>(lpEvent);
            CGS_ASSERT_AT(lpCheckpointTriggerEvent, "lpCheckpointTriggerEvent", CGS_ARTIST_FILE, 4285);
            CGS_ASSERT_AT(lpCheckpointTriggerEvent->miCheckpointIndex != -1, "lpCheckpointTriggerEvent->miCheckpointIndex != -1", CGS_ARTIST_FILE, 4286);
            CGS_ASSERT_AT(lpCheckpointTriggerEvent->miCheckpointIndex < KI_MAX_LANDMARKS_IN_MODE,
                       "lpCheckpointTriggerEvent->miCheckpointIndex < KI_MAX_LANDMARKS_IN_MODE", CGS_ARTIST_FILE, 4287);
            CGS_ASSERT_AT(lpCheckpointTriggerEvent->mNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
                       "lpCheckpointTriggerEvent->mNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 4288);
            mModeManager.RemoteRaceCarHitsCheckpoint(lpCheckpointTriggerEvent->mNetworkPlayerID,
                                                     lpCheckpointTriggerEvent->miCheckpointIndex);
            break;
        }

        case E_EVENT_GUI_FINISHED_OFFLINE_PRE_EVENT:
            mModeManager.FinishOfflineModeIntro();
            break;

        case E_EVENT_ROAD_RULE_BATCH_DATA_REQUEST:
        {
            RoadRulesBatchQueryAction lRoadRulesBatchQueryAction;
            mStreetManager.FillInRoadRulesQuery(&lRoadRulesBatchQueryAction);
            lpOutputActionQueue->AddGameAction(lRoadRulesBatchQueryAction);
            break;
        }

        case E_EVENT_GUI_SWITCHES_ROAD_RULE_STATE:
        {
            const GUISwitchRoadRuleStateEvent* lpRoadRuleStateEvent =
                reinterpret_cast<const GUISwitchRoadRuleStateEvent*>(lpEvent);

            switch (lpRoadRuleStateEvent->meRoadRuleState)
            {
            case GUISwitchRoadRuleStateEvent::E_ROAD_RULE_STATE_OFF:
                mRoadRulesManager.SetActiveRoadRule(lpOutputActionQueue, E_ACTIVE_ROAD_RULE_NONE);
                break;

            case GUISwitchRoadRuleStateEvent::E_ROAD_RULE_STATE_TIME:
                if (mModeManager.IsOnlineGameMode())
                {
                    mRoadRulesManager.SetActiveRoadRule(lpOutputActionQueue, E_ACTIVE_ROAD_RULE_ONLINE_TIME);
                }
                else
                {
                    mRoadRulesManager.SetActiveRoadRule(lpOutputActionQueue, E_ACTIVE_ROAD_RULE_OFFLINE_TIME);
                }
                break;

            case GUISwitchRoadRuleStateEvent::E_ROAD_RULE_STATE_CRASH:
                if (mModeManager.IsOnlineGameMode())
                {
                    mRoadRulesManager.SetActiveRoadRule(lpOutputActionQueue, E_ACTIVE_ROAD_RULE_ONLINE_CRASH);
                }
                else
                {
                    mRoadRulesManager.SetActiveRoadRule(lpOutputActionQueue, E_ACTIVE_ROAD_RULE_OFFLINE_CRASH);
                }
                break;

            default:
                CGS_FAIL_AT("Unknown road rule", CGS_ARTIST_FILE, 4352);
                break;
            }
            break;
        }

        case E_EVENT_PLAYER_CAN_SKIP_CRASH:
        {
            HUDMessagePlayerCanSkipCrashAction lSkipCrashAction;
            lpOutputActionQueue->AddGameAction(lSkipCrashAction);
            break;
        }

        case E_EVENT_PLAYER_CRASH_ENDING:
        {
            PlayerCrashEndingSoonAction lCrashEndingSoonAction;
            lpOutputActionQueue->AddGameAction(lCrashEndingSoonAction);
            break;
        }

        case E_EVENT_BOOST_TIME_COMPLETE:
            mModeManager.ProcessEvent(E_EVENT_BOOST_TIME_COMPLETE, lpEvent, mfSimTimeStep);
            break;

        case E_EVENT_ONLINE_RIVAL_COUNT:
        {
            const OnlineRivalCount* lpRivalCountEvent =
                reinterpret_cast<const OnlineRivalCount*>(lpEvent);
            mAchievementManager.OnRivalAdded(lpRivalCountEvent->miRivalCount);
            break;
        }

        case E_EVENT_ONLINE_CAUGHT_FEVER:
            mAchievementManager.OnCaughtFever();
            break;

        case E_EVENT_ONLINE_MUGSHOT_SENT:
            mProgressionManager.OnMugshotSent();
            break;

        case E_EVENT_LEFT_ONLINE_POST_EVENT:
            mModeManager.LeftOnlinePostEvent();
            break;

        case E_EVENT_MODE_MANAGER_ROUTE_INFO:
        {
            const ModeManagerRouteInfoEvent* lpRouteInfoEvent =
                reinterpret_cast<const ModeManagerRouteInfoEvent*>(lpEvent);
            CGS_ASSERT_AT(lpRouteInfoEvent, "lpRouteInfoEvent", CGS_ARTIST_FILE, 4424);
            mModeManager.HandleCheckpointDistanceResponse(lpRouteInfoEvent);
            break;
        }

        case E_EVENT_BUDDY_REMOVED:
        {
            const BuddyRemovedEvent* lpBuddyRemovedEvent =
                reinterpret_cast<const BuddyRemovedEvent*>(lpEvent);
            CGS_ASSERT_AT(lpBuddyRemovedEvent, "lpBuddyRemovedEvent", CGS_ARTIST_FILE, 4435);
            mStreetManager.ProcessBuddyRemoved(lpOutput, lpBuddyRemovedEvent);
            break;
        }

        case E_EVENT_INSTANT_FREEBURN:
        {
            const InstantFreeburnEvent* lpInstantFreeburnEvent =
                reinterpret_cast<const InstantFreeburnEvent*>(lpEvent);
            CGS_ASSERT_AT(lpInstantFreeburnEvent, "lpInstantFreeburnEvent", CGS_ARTIST_FILE, 4449);

            // No car unlocks while an instant free-burn is under way.
            mCarSelectManager.SetCarUnlockEnabled(!lpInstantFreeburnEvent->mbIsDoingInstantFreeburn);
            break;
        }

        case 152:
        {
            const TargetEventScoreEvent* lpTargetEventScore =
                reinterpret_cast<const TargetEventScoreEvent*>(lpEvent);
            CGS_ASSERT_AT(lpTargetEventScore, "lpTargetEventScore", CGS_ARTIST_FILE, 4465);

            BrnProgression::Profile* lpProfile = mProgressionManager.GetProfile();
            CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 4469);

            if (lpTargetEventScore->mbRemove)
            {
                lpProfile->RemoveTargetEventScore(lpTargetEventScore->mEventId);
            }
            else
            {
                lpProfile->SetTargetEventScore(lpTargetEventScore->mHead, lpTargetEventScore->mEventId,
                                               lpTargetEventScore->miScore);
            }

            TargetEventScoreChangedResponse lResponse;
            // The record head opens with the holder's name.
            lResponse.mPlayerName.Construct(reinterpret_cast<const char*>(&lpTargetEventScore->mHead));
            lResponse.mbRemoved = lpTargetEventScore->mbRemove;

            CGS_ASSERT_AT(lpOutputActionQueue, "lpOutputActionQueue", CGS_ARTIST_FILE, 4487);
            lpOutputActionQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lResponse),
                                              TargetEventScoreChangedResponse::KI_GAME_ACTION_TYPE, sizeof(lResponse));
            break;
        }

        case 153:
        {
            const DldScoreboardEvent* lpDldScoreboardEvent =
                reinterpret_cast<const DldScoreboardEvent*>(lpEvent);
            CGS_ASSERT_AT(lpDldScoreboardEvent, "lpDldScoreboardEvent", CGS_ARTIST_FILE, 4500);

            BrnProgression::Profile* lpProfile = mProgressionManager.GetProfile();
            CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 4504);

            const TargetEventScore* lpTargetEventScore =
                lpProfile->GetTargetEvent(lpDldScoreboardEvent->mEventId);
            if (lpTargetEventScore != 0)
            {
                DldScoreboardResponse lResponse;
                // The record head opens with the holder's name.
                lResponse.mPlayerName.Construct(reinterpret_cast<const char*>(&lpTargetEventScore->mHead));

                CGS_ASSERT_AT(lpOutputActionQueue, "lpOutputActionQueue", CGS_ARTIST_FILE, 4515);
                lpOutputActionQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lResponse),
                                          DldScoreboardResponse::KI_GAME_ACTION_TYPE, sizeof(lResponse));
            }
            break;
        }

        case 175:
        {
            const UploadedModeScoresEvent* lpUploadedModeScoresEvent =
                reinterpret_cast<const UploadedModeScoresEvent*>(lpEvent);
            CGS_ASSERT_AT(lpUploadedModeScoresEvent, "lpUploadedModeScoresEvent", CGS_ARTIST_FILE, 4529);

            BrnProgression::Profile* lpProfile = mProgressionManager.GetProfile();
            CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 4533);

            for (u32 luIndex = 0; luIndex < lpUploadedModeScoresEvent->maEventIds.GetLength(); ++luIndex)
            {
                lpProfile->RemoveEventScoreToUpload(lpUploadedModeScoresEvent->maEventIds.GetItem(luIndex));
            }
            break;
        }

        case 142:
              // a remote player's online stunt score
        {
            const StuntScoreUpdatedEvent* lpStuntScoreEvent =
                reinterpret_cast<const StuntScoreUpdatedEvent*>(lpEvent);
            mModeManager.SetNetworkStuntScore(lpStuntScoreEvent->mNetworkPlayerID, lpStuntScoreEvent->miStuntScore);
            break;
        }

        case 143:
              // a remote player's stunt multiplier
        {
            const StuntMultiplierEvent* lpMultiplierEvent =
                reinterpret_cast<const StuntMultiplierEvent*>(lpEvent);
            CGS_ASSERT_AT(lpMultiplierEvent, "lpMultiplierEvent", CGS_ARTIST_FILE, 4557);
            BrnNetwork::StuntMultiplierMessage::MultiplierInfo lMultiplierInfo;
            std::memcpy(&lMultiplierInfo, &lpMultiplierEvent->mi64MultiplierData, sizeof(lMultiplierInfo));
            mModeManager.GetScoringSystem()->SetNetworkStuntMultiplier(lpMultiplierEvent->mNetworkPlayerID,
                                                                       lpMultiplierEvent->miStuntMultiplier,
                                                                       lMultiplierInfo);
            break;
        }

        case 154:
              // the host's team selection
        {
            const TeamSelectionEvent* lpTeamSelectionEvent =
                reinterpret_cast<const TeamSelectionEvent*>(lpEvent);
            CGS_ASSERT_AT(lpTeamSelectionEvent, "lpTeamSelectionEvent", CGS_ARTIST_FILE, 4573);

            for (::EActiveRaceCarIndex leRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_0;
                 leRaceCarIndex < ::E_ACTIVE_RACE_CAR_INDEX_COUNT; leRaceCarIndex++)
            {
                if (lpTeamSelectionEvent->maePlayerTeam[leRaceCarIndex] != E_PLAYER_TEAM_NONE)
                {
                    CGS_ASSERT_AT(mModeManager.GetScoringSystem(), "mModeManager.GetScoringSystem()", CGS_ARTIST_FILE, 4580);
                    mModeManager.GetScoringSystem()->SetPlayerTeam(leRaceCarIndex, lpTeamSelectionEvent->maePlayerTeam[leRaceCarIndex]);
                }
            }
            break;
        }

        case E_EVENT_CONFIG_CONTROLLER:
        case E_EVENT_PLAYER_CAR_PLACED_ON_TRACK:
        case E_EVENT_VEHICLE_CRASHED:
        case E_EVENT_REQUEST_FREE_ROAM_TRACKER:
        case E_EVENT_ONLINE_CREATED_CUSTOM_ROUTE:
            break;

        default:
            CGS_FAIL_STREAM_AT("Unexpected game event result id:" << liEventType << "\n", CGS_ARTIST_FILE, 4589);
            break;
        }

        liEventType = lpEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }

    if (mbPropSystemNeedsProgression == true)
    {
        PropSmashReportAction lAction;
        lAction.SetHitProps(&mProgressionManager.GetProfile()->GetHitProps());
        lpOutputActionQueue->AddGameAction(lAction);
        mbPropSystemNeedsProgression = false;
    }

    CgsDev::PerfMonCpu::StopMonitor(miProcessEventsPM);
}

} // namespace BrnGameState
