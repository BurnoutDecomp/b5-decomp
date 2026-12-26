// GameState-to-X bridges. ARTIST 0x823EE880 is recovered below with its direct
// output builders in EventStatusGuiEvents/EventStartsGuiEvents. The network
// wrapper remains deferred; the action translator has its separately owned TU.
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/GameBridgeGameStateToX.cpp"
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Game/GameBridgeGameStateToX.h"
#include "GameSource/Game/GameBridgeControllerToX.h"                // CgsGui::GuiModule + AddGuiEvent<T> (established placeholder home)

// [gateui] the real GUI-event payload homes (the two placeholders this TU used to fork live here).
#include "GameSource/Gui/Events/BrnGuiEventOnlinePostEvent.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                    // BrnGui::GuiTakedownEvent / GuiSoftTakedownEvent
// GameSource/Gui/BrnGuiDemangledEventTypes.h is DELIBERATELY NOT INCLUDED HERE, and that is a
// MEASURED blocker, not a preference. It re-defines two payload types that are ALSO forked in
// headers this TU already reaches through BrnGameModule.hpp:
//     BrnGuiDemangledEventTypes.h GuiEventNetworkPlayerImage
//         vs GameSource/Gui/CustomRenderer/Renderers/BrnNetworkPlayerImageRenderer.h
//     BrnGuiDemangledEventTypes.h GuiEventToggleChangeCarMessage
//         vs GameSource/Game/GameBridgeControllerToX.h
// Both forks are pre-existing and neither is repaired here: deleting the
// GameBridgeControllerToX.h fork (this lane's half) would force ITS TU to include the demangled
// header, where the renderer fork -- a Gui-lane file -- would break it in turn. Filed as a
// shared_header_request; the consequence for this TU is the parked autosave-request post in the
// action-58 arm of the stunt sibling.
#include "GameSource/GameState/BrnGameActions.h"                   // BrnGameState::GameStateModuleIO action payloads
#include "GameSource/GameState/BrnGameStateModuleIO.h"             // GameStateModuleIO::OutputBuffer / GameActionQueue
#include "GameSource/GameState/TakedownManager/BrnTakedownManagerTypes.h"  // BrnGameState::TakedownEvent
#include "GameShared/GameClasses/Module/CgsEventQueue.h"           // CgsModule::BaseEventQueue / EventQueue<TakedownEvent,8>
#include "GameShared/GameClasses/Gui/CgsGuiModuleIO.h"             // CgsGuiModuleIO::InputBuffer::GetGuiEvents()
#include "GameShared/GameClasses/Development/Log/CgsLog.h"         // [td-gui] PC witness
#include "GameSource/GameState/SharedIO/BrnGameStateToGuiIOInterfaces.h"
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"
#include <cstring>
#include <cstdlib>                                                  // std::getenv ([td-gui] switch)

namespace BrnGui
{
// The table at 0x820654E4 points at the game unit's own strings 0x82034DEC, 0x82034DE0, 0x82034DD4 and 0x82034DC8.
const char* const KAPC_INGAME_FSM_NAMES[E_GUI_HUD_NUMSFSMS] =
{
    "BRNBOOTFSM",
    "BRNFBFSM",
    "BRNEVENTFSM",
    "BRNONHUDFSM",
};
}

namespace BrnGame
{
    // DWARF GameBridgeGameStateToX.cpp:318. The first valid blue-team car runs the burning home run
    // (ARTIST inlines it at 0x823EEBC0..0x823EEC0C).
    static EActiveRaceCarIndex GetOnlineRunnerRaceCarIndex(
        const BrnGameState::GameStateModuleIO::ScoringOutputInterface* lpScoringOutputInterface,
        const BrnGameState::GameStateModuleIO::OnlineScoringOutputInterface* lpOnlScoringOutputInterface)
    {
        for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
             leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
        {
            if (lpScoringOutputInterface->mabValid[leActiveRaceCarIndex] &&
                lpOnlScoringOutputInterface->maePlayerTeam[leActiveRaceCarIndex] == BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM)
            {
                return leActiveRaceCarIndex;
            }
        }

        return E_ACTIVE_RACE_CAR_INDEX_INVALID;
    }

    // ARTIST 0x823EE880.
    void BrnGameModule::BridgeGameStateToGui(
        CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput,
        const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutput)
    {
        using namespace BrnGameState::GameStateModuleIO;

        CGS_ASSERT_AT(lpGuiInput != 0, "lpGuiInput", CGS_ARTIST_FILE, 423);
        CGS_ASSERT_AT(lpGameStateOutput != 0, "lpGameStateOutput", CGS_ARTIST_FILE, 424);

        const ScoringOutputInterface* lpScoringOutputInterface = lpGameStateOutput->GetScoringOutputInterface();
        const OnlineScoringOutputInterface* lpOnlScoringOutputInterface = lpGameStateOutput->GetOnlineScoringOutputInterface();
        BrnGui::GuiEventCurrentStatus lCurrentStatusEvent;
        s32 liIndex;
        EActiveRaceCarIndex leRunnerActiveRaceCarIndex;

        CGS_ASSERT_AT(lpScoringOutputInterface != 0, "lpScoringOutputInterface", CGS_ARTIST_FILE, 431);
        CGS_ASSERT_AT(lpOnlScoringOutputInterface != 0, "lpOnlScoringOutputInterface", CGS_ARTIST_FILE, 432);
        CGS_ASSERT_AT(lpGuiInput->GetGuiEvents() != 0, "lpGuiInput->GetGuiEvents()", CGS_ARTIST_FILE, 434);
        CGS_ASSERT_AT(lpGameStateOutput->GetGuiEventQueue() != 0, "lpGameStateOutput->GetGuiEventQueue()", CGS_ARTIST_FILE, 435);

        lpGuiInput->GetGuiEvents()->AppendGuiQueue(*lpGameStateOutput->GetGuiEventQueue());

        BrnGui::GuiEventRaceDistanceRemaining lDistanceRemainingEvent;
        EActiveRaceCarIndex leActiveRaceCarIndex;
        for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
        {
            if (lpScoringOutputInterface->mabValid[leActiveRaceCarIndex] == true)
            {
                if (IsOnlineFreeBurnLobby(lpScoringOutputInterface->meGameModeType))
                {
                    lDistanceRemainingEvent.mafDistanceToFinish[leActiveRaceCarIndex] =
                        static_cast<f32>(lpScoringOutputInterface->maiNumRoadsRuled[leActiveRaceCarIndex]);
                }
                else
                {
                    lDistanceRemainingEvent.mafDistanceToFinish[leActiveRaceCarIndex] =
                        lpScoringOutputInterface->maCarScoreData[leActiveRaceCarIndex].GetDistanceToFinishLive();
                }

                lDistanceRemainingEvent.maCarId[leActiveRaceCarIndex] = lpScoringOutputInterface->maCarIds[leActiveRaceCarIndex];
                lDistanceRemainingEvent.mabPlayerEliminated[leActiveRaceCarIndex] = lpScoringOutputInterface->mabPlayerEliminated[leActiveRaceCarIndex];
                lDistanceRemainingEvent.mabValid[leActiveRaceCarIndex] = true;
                lDistanceRemainingEvent.maiOnlineStuntScore[leActiveRaceCarIndex] = lpScoringOutputInterface->maCarScoreData[leActiveRaceCarIndex].GetOnlineStuntScore();
            }
            else
            {
                lDistanceRemainingEvent.mafDistanceToFinish[leActiveRaceCarIndex] = 0.0f;
                lDistanceRemainingEvent.maCarId[leActiveRaceCarIndex] = 0;
                lDistanceRemainingEvent.mabPlayerEliminated[leActiveRaceCarIndex] = false;
                lDistanceRemainingEvent.mabValid[leActiveRaceCarIndex] = false;
                lDistanceRemainingEvent.maiOnlineStuntScore[leActiveRaceCarIndex] = 0;
            }
        }
        mGuiModule.AddGuiEvent(lDistanceRemainingEvent, lpGuiInput);

        BrnGui::GuiEventRaceDistanceToCheckpoint lDistanceToCheckpoint;
        lDistanceToCheckpoint.mfDistanceToCheckpoint =
            lpScoringOutputInterface->maCarScoreData[lpScoringOutputInterface->mePlayerRaceCarIndex].GetDistanceToNextCheckpointLive();
        mGuiModule.AddGuiEvent(lDistanceToCheckpoint, lpGuiInput);

        CGS_ASSERT_AT(mTimerStatusInterface.GetGameTimerStatus() != 0, "mTimerStatusInterface.GetGameTimerStatus()", CGS_ARTIST_FILE, 481);
        lCurrentStatusEvent.mTime = mTimerStatusInterface.GetGameTimerStatus()->GetTime();
        lCurrentStatusEvent.mfTimestep = mTimerStatusInterface.GetGameTimerStatus()->GetCurrentTimeStep();
        lCurrentStatusEvent.mfDistanceToFinishLive =
            lpScoringOutputInterface->maCarScoreData[lpScoringOutputInterface->mePlayerRaceCarIndex].GetDistanceToFinishLive();
        lCurrentStatusEvent.mfDistanceDrivenInCurrentCar = lpScoringOutputInterface->mfDistanceDrivenInCurrentCar;
        memcpy(lCurrentStatusEvent.maePlayerTeam, lpOnlScoringOutputInterface->maePlayerTeam, sizeof(lCurrentStatusEvent.maePlayerTeam));

        leRunnerActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
        if (lpScoringOutputInterface->meGameModeType == E_MODE_ONLINE_BURNING_HOME_RUN)
        {
            leRunnerActiveRaceCarIndex = GetOnlineRunnerRaceCarIndex(lpScoringOutputInterface, lpOnlScoringOutputInterface);
        }

        if (leRunnerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
        {
            CGS_ASSERT_AT(E_ACTIVE_RACE_CAR_INDEX_COUNT > leRunnerActiveRaceCarIndex,
                          "E_ACTIVE_RACE_CAR_INDEX_COUNT > leRunnerActiveRaceCarIndex", CGS_ARTIST_FILE, 505);
            CGS_ASSERT_AT(E_ACTIVE_RACE_CAR_INDEX_0 <= leRunnerActiveRaceCarIndex,
                          "E_ACTIVE_RACE_CAR_INDEX_0 <= leRunnerActiveRaceCarIndex", CGS_ARTIST_FILE, 506);
            lCurrentStatusEvent.miNumRemainingCheckpoints =
                lpScoringOutputInterface->maCarCheckpointData[leRunnerActiveRaceCarIndex].GetAllRemainingCheckpointIndexes(
                    lCurrentStatusEvent.maiRemainingCheckpointIndexes);
        }
        else
        {
            lCurrentStatusEvent.miNumRemainingCheckpoints = 0;
        }
        mGuiModule.AddGuiEvent(lCurrentStatusEvent, lpGuiInput);

        if (IsShowtimeGameMode(lpScoringOutputInterface->meGameModeType) || lpScoringOutputInterface->meGameModeType != E_MODE_NONE)
        {
            BrnGui::GuiEventScoreUpdate lScoreUpdate;
            lScoreUpdate.meCurrentMedalTarget = lpScoringOutputInterface->meCurrentMedalTarget;
            lScoreUpdate.mfDistanceToNextCheckpoint =
                lpScoringOutputInterface->maCarScoreData[lpScoringOutputInterface->mePlayerRaceCarIndex].GetDistanceToNextCheckpointLive();
            lScoreUpdate.mfModeTime = lpScoringOutputInterface->mfModeTimeElapsed;
            switch (lpScoringOutputInterface->meGameModeType)
            {
                case E_MODE_ROAD_RAGE:
                case E_MODE_STUNT_ATTACK:
                case E_MODE_ONLINE_FUGITIVE:
                case E_MODE_ONLINE_FREE_BURN:
                case E_MODE_ONLINE_MODE_END:
                    lScoreUpdate.mfModeTime = rw::math::fpu::Max(lpScoringOutputInterface->mfModeTimeRemaining, 0.0f);
                    break;

                default:
                    break;
            }
            lScoreUpdate.mfCurrentTargetModeTime = lpScoringOutputInterface->mfCurrentTargetModeTime;
            lScoreUpdate.mbTimerActive = lpScoringOutputInterface->mbTimerActive;
            mGuiModule.AddGuiEvent(lScoreUpdate, lpGuiInput);

            switch (lpScoringOutputInterface->meGameModeType)
            {
                case E_MODE_ROAD_RAGE:
                {
                    BrnGui::GuiRoadRageScoreUpdate lRoadRageUpdate;
                    lRoadRageUpdate.miCurrentTakedowns = lpScoringOutputInterface->miRoadRageNumTakedowns;
                    lRoadRageUpdate.miTargetTakedowns = lpScoringOutputInterface->miRoadRageTakedownTarget;
                    mGuiModule.AddGuiEvent(lRoadRageUpdate, lpGuiInput);
                    break;
                }

                case E_MODE_PURSUIT:
                {
                    BrnGui::GuiPursuitScoreUpdate lPursuitUpdate;
                    lPursuitUpdate.miRivalDamage = lpScoringOutputInterface->miPursuitCarDamageLeft;
                    mGuiModule.AddGuiEvent(lPursuitUpdate, lpGuiInput);
                    break;
                }

                case E_MODE_OFFLINE_SHOWTIME:
                case E_MODE_ONLINE_SHOWTIME:
                {
                    BrnGui::GuiCrashScoreUpdate lCrashUpdate;
                    lCrashUpdate.miCarsCrashed = lpScoringOutputInterface->miShowtimeCarsCrashed;
                    lCrashUpdate.mfDistanceTravelled = lpScoringOutputInterface->mfShowtimeDistanceTravelled;
                    lCrashUpdate.miComboMultiplier = lpScoringOutputInterface->miShowtimeComboMultiplier;
                    lCrashUpdate.miScoreMultiplier = lpScoringOutputInterface->miShowtimeScoreMultiplier;
                    mGuiModule.AddGuiEvent(lCrashUpdate, lpGuiInput);
                    break;
                }

                case E_MODE_STUNT_ATTACK:
                case E_MODE_TRAFFIC_ATTACK:
                case E_MODE_ONLINE_FUGITIVE:
                case E_MODE_ONLINE_FREE_BURN:
                case E_MODE_ONLINE_MODE_END:
                {
                    BrnGui::GuiAttackScoreUpdate lAttackUpdate;
                    lAttackUpdate.miCurrentScore = lpScoringOutputInterface->miCurrentScore;
                    lAttackUpdate.mfComboWarningTimeActive = lpScoringOutputInterface->mfComboWarningTimeActive;
                    lAttackUpdate.miTargetScore = lpScoringOutputInterface->miTargetScore;
                    lAttackUpdate.miComboScore = lpScoringOutputInterface->miComboScore;
                    lAttackUpdate.miComboMultiplier = lpScoringOutputInterface->miComboMultiplier;
                    lAttackUpdate.muCurrentStunts = lpScoringOutputInterface->muCurrentStunts;
                    lAttackUpdate.muAllStunts = lpScoringOutputInterface->muAllStunts;
                    lAttackUpdate.mbComboWarningActive = lpScoringOutputInterface->mbComboWarningActive;
                    lAttackUpdate.mbComboInProgress = lpScoringOutputInterface->mbComboInProgress;
                    for (s32 liIndex = 0; liIndex < 1; ++liIndex)
                    {
                        lAttackUpdate.maStunts[liIndex] = lpScoringOutputInterface->maStunts[liIndex];
                    }
                    mGuiModule.AddGuiEvent(lAttackUpdate, lpGuiInput);
                    break;
                }

                default:
                    break;
            }
        }

        if (lpScoringOutputInterface->mbIsOnlineGameMode && lpScoringOutputInterface->miNumPlayersInGame > 0)
        {
            BrnGui::GuiEventOnlinePostEvent lOnlinePostEvent;
            CarScoreData lCarScoreData;
            BrnGameState::EOnlineAwardID leOnlineAwardID;
            s32 liAwardParameter;

            for (EPlayerTeam leTeam = E_PLAYER_TEAM_NONE; leTeam < E_PLAYER_TEAM_COUNT; leTeam++)
            {
                lOnlinePostEvent.maHeader[leTeam] = lpScoringOutputInterface->maiTeamStuntScores[leTeam];
            }

            lOnlinePostEvent.miNumPlayersInEvent = lpScoringOutputInterface->miNumPlayersInGame;
            lOnlinePostEvent.miNumPlayersFinishedEvent = 0;
            lOnlinePostEvent.miNumAwardsGiven = 0;

            EActiveRaceCarIndex leOnlinePlayerActiveRaceCarIndex;
            s32 liOnlinePlayerIndex = 0;
            for (leOnlinePlayerActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                 leOnlinePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leOnlinePlayerActiveRaceCarIndex++)
            {
                if (lpScoringOutputInterface->mabValid[leOnlinePlayerActiveRaceCarIndex])
                {
                    lCarScoreData = lpScoringOutputInterface->maCarScoreData[leOnlinePlayerActiveRaceCarIndex];
                    leOnlineAwardID = lpOnlScoringOutputInterface->maOnlineAwards[leOnlinePlayerActiveRaceCarIndex];
                    liAwardParameter = lpOnlScoringOutputInterface->maiOnlineAwardVariables[leOnlinePlayerActiveRaceCarIndex];

                    lOnlinePostEvent.maRecords[liOnlinePlayerIndex].meActiveRaceCarIndex = leOnlinePlayerActiveRaceCarIndex;
                    lOnlinePostEvent.maRecords[liOnlinePlayerIndex].mfFinishingTime = lCarScoreData.GetFinishTime().GetFloatVal();
                    lOnlinePostEvent.maRecords[liOnlinePlayerIndex].mFinishingTime = lCarScoreData.GetFinishTime();
                    lOnlinePostEvent.maRecords[liOnlinePlayerIndex].mfDistanceFromFinish = lCarScoreData.GetDistanceToFinish();
                    lOnlinePostEvent.maRecords[liOnlinePlayerIndex].muValue14 = lCarScoreData.GetOnlineStuntScore();
                    lOnlinePostEvent.maRecords[liOnlinePlayerIndex].miPointsFromThisRound = lCarScoreData.GetOnlineFinishPositionScore();
                    lOnlinePostEvent.maRecords[liOnlinePlayerIndex].miResultsTablePosition = lCarScoreData.GetOnlineStandingsPosition();
                    lOnlinePostEvent.maRecords[liOnlinePlayerIndex].miTotalPoints = lpScoringOutputInterface->maiCumulativeScoreData[leOnlinePlayerActiveRaceCarIndex];
                    lOnlinePostEvent.maRecords[liOnlinePlayerIndex].mbHasTimedOut = lCarScoreData.GetTimedOut();
                    lOnlinePostEvent.maRecords[liOnlinePlayerIndex].mbHasDisconnected = lCarScoreData.GetDisconnected();
                    lOnlinePostEvent.maRecords[liOnlinePlayerIndex].mbWasEliminated = (lCarScoreData.GetEliminatorRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_INVALID);
                    lOnlinePostEvent.maRecords[liOnlinePlayerIndex].miEliminations = lCarScoreData.GetNumEliminations();
                    lOnlinePostEvent.maRecords[liOnlinePlayerIndex].miLandmarksVisited = lCarScoreData.GetOnlinePostEventValueC0();
                    lOnlinePostEvent.maRecords[liOnlinePlayerIndex].miCumulativeLandmarksVisited = lCarScoreData.GetCumulativeCheckpoints();

                    if (lOnlinePostEvent.maRecords[liOnlinePlayerIndex].mfFinishingTime > 0.0f ||
                        lOnlinePostEvent.maRecords[liOnlinePlayerIndex].mbHasTimedOut ||
                        lOnlinePostEvent.maRecords[liOnlinePlayerIndex].mbHasDisconnected)
                    {
                        ++lOnlinePostEvent.miNumPlayersFinishedEvent;
                    }

                    if (leOnlineAwardID != BrnGameState::E_ONLINE_AWARD_INVALID)
                    {
                        lOnlinePostEvent.maOnlineAwards[lOnlinePostEvent.miNumAwardsGiven].meOnlineAwardID = leOnlineAwardID;
                        lOnlinePostEvent.maOnlineAwards[lOnlinePostEvent.miNumAwardsGiven].mePlayerActiveRaceCarIndex = leOnlinePlayerActiveRaceCarIndex;
                        lOnlinePostEvent.maOnlineAwards[lOnlinePostEvent.miNumAwardsGiven].miAwardVariable = liAwardParameter;
                        ++lOnlinePostEvent.miNumAwardsGiven;
                    }

                    ++liOnlinePlayerIndex;
                }
            }
            mGuiModule.AddGuiEvent(lOnlinePostEvent, lpGuiInput);
        }

        if (lpGameStateOutput->GetSetUpAllEventStartsInterfaceIsValid())
        {
            const SetUpAllEventStartsInterface* lpSetUpAllEventStartsInterface = &lpGameStateOutput->GetSetUpAllEventStartsInterface();
            BrnGui::GuiEventUpdateEventStarts lEventStarts;
            lEventStarts.mEventStarts = *lpSetUpAllEventStartsInterface;
            mGuiModule.AddGuiEvent(lEventStarts, lpGuiInput);
        }

        if (lpGameStateOutput->GetSpecificGameModeEventInterfaceIsValid())
        {
            const SpecificGameModeEventInterface* lpSpecificGameModeEventInterface = &lpGameStateOutput->GetSpecificGameModeEventInterface();
            BrnGui::GuiEventSpecificPresetRaces lSpecificPresetRaces;
            lSpecificPresetRaces.mEvents = *lpSpecificGameModeEventInterface;
            mGuiModule.AddGuiEvent(lSpecificPresetRaces, lpGuiInput);
        }

        TranslateGameActionsToGuiEvents(lpGuiInput, lpGameStateOutput);

        CGS_ASSERT_AT(lpGameStateOutput->GetTakedownEventOutputQueue() != 0,
                   "lpGameStateOutput->GetTakedownEventOutputQueue()", CGS_ARTIST_FILE, 727);
        TranslateTakedownsToGuiEvents(lpGuiInput, lpGameStateOutput->GetTakedownEventOutputQueue(),
                                      lpScoringOutputInterface->mePlayerRaceCarIndex);

        CGS_ASSERT_AT(lpGameStateOutput->GetGameStateToGuiInterface() != 0,
                   "lpGameStateOutput->GetGameStateToGuiInterface()", CGS_ARTIST_FILE, 731);
        TranslateGuiInterfaceToGuiEvents(lpGuiInput, lpGameStateOutput->GetGameStateToGuiInterface());

        CgsGui::GuiEventTimeInfo lTimeInfo;
        lTimeInfo.Set(mTimerStatusInterface.GetGameTimerStatus()->GetCurrentTimeStep(),
                      mTimerStatusInterface.GetGameTimerStatus()->GetTime().GetFloatVal());
        mGuiModule.AddGuiEvent(lTimeInfo, lpGuiInput);
    }

    void BrnGameModule::TranslateGuiInterfaceToGuiEvents(
        CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput,
        const BrnGameState::GameStateModuleIO::GameStateToGuiInterface* lpGameToGuiInterface)
    {
        typedef BrnGameState::GameStateModuleIO::GameStateToGuiInterface GameStateToGuiInterface;

        s32 liIndex;

        const GameStateToGuiInterface::NewDirtyTrickQueue* lpDirtyTrickNewQueue =
            lpGameToGuiInterface->GetNewDirtyTrickQueue();                      // + 4
        const GameStateToGuiInterface::DirtyTrickTriggeredQueue* lpDirtyTrickTriggeredQueue =
            lpGameToGuiInterface->GetDirtyTrickTriggeredQueue();                // + 0x40
        const GameStateToGuiInterface::DirtyTrickEndingQueue* lpDirtyTrickEndingQueue =
            lpGameToGuiInterface->GetDirtyTrickEndingQueue();                   // + 0x7C
        const GameStateToGuiInterface::OvertakeEventQueue* lpOvertakeQueue =
            lpGameToGuiInterface->GetOvertakeEventQueue();                      // + 0xC8
        const GameStateToGuiInterface::FinishedRaceEventQueue* lpFinishRaceQueue =
            lpGameToGuiInterface->GetFinishedRaceEventQueue();                  // + 0xF4
        const GameStateToGuiInterface::TookLeadEventQueue* lpTookLeadEventQueue =
            lpGameToGuiInterface->GetTookLeadEventQueue();                      // + 0x120
        const GameStateToGuiInterface::TookLastEventQueue* lpTookLastEventQueue =
            lpGameToGuiInterface->GetTookLastEventQueue();                      // + 0x140
        const GameStateToGuiInterface::OnTailEventQueue* lpOnTailEventQueue =
            lpGameToGuiInterface->GetOnTailEventQueue();                        // + 0x160

        const s32 liDTNewLength       = lpDirtyTrickNewQueue->GetLength();
        const s32 liDTTriggeredLength = lpDirtyTrickTriggeredQueue->GetLength();
        const s32 liDTEndedLength     = lpDirtyTrickEndingQueue->GetLength();
        const s32 liOvertakeLength    = lpOvertakeQueue->GetLength();
        const s32 liFinishRaceLength  = lpFinishRaceQueue->GetLength();
        const s32 liTookLeadLength    = lpTookLeadEventQueue->GetLength();
        const s32 liTookLastLength    = lpTookLastEventQueue->GetLength();
        const s32 liOnTailQueueLength = lpOnTailEventQueue->GetLength();

        for (liIndex = 0; liIndex < liDTNewLength; ++liIndex)
        {
            const BrnGameState::GameStateToGuiNewDirtyTrick lDirtyTrickNew =
                lpDirtyTrickNewQueue->GetEvent(liIndex);
            BrnGui::GuiDirtyTrickNewEvent lGuiDirtyTrickNewEvent;
            lGuiDirtyTrickNewEvent.meAggressorActiveRaceCarIndex = lDirtyTrickNew.meAggressorActiveRaceCarIndex;
            lGuiDirtyTrickNewEvent.meVictimActiveRaceCarIndex    = lDirtyTrickNew.meVictimActiveRaceCarIndex;
            lGuiDirtyTrickNewEvent.meTrickType                   = lDirtyTrickNew.meTrickType;
            mGuiModule.AddGuiEvent(lGuiDirtyTrickNewEvent, lpGuiInput);                   // 177 / 12
        }

        for (liIndex = 0; liIndex < liDTTriggeredLength; ++liIndex)
        {
            const BrnGameState::GameStateToGuiTriggeredDirtyTrick lDirtyTrickTriggered =
                lpDirtyTrickTriggeredQueue->GetEvent(liIndex);
            BrnGui::GuiDirtyTrickTriggerEvent lGuiDirtyTrickTriggerEvent;
            lGuiDirtyTrickTriggerEvent.meAggressorActiveRaceCarIndex = lDirtyTrickTriggered.meAggressorActiveRaceCarIndex;
            lGuiDirtyTrickTriggerEvent.meVictimActiveRaceCarIndex    = lDirtyTrickTriggered.meVictimActiveRaceCarIndex;
            lGuiDirtyTrickTriggerEvent.meTrickType                   = lDirtyTrickTriggered.meTrickType;
            mGuiModule.AddGuiEvent(lGuiDirtyTrickTriggerEvent, lpGuiInput);               // 179 / 12
        }

        for (liIndex = 0; liIndex < liDTEndedLength; ++liIndex)
        {
            const BrnGameState::GameStateToGuiEndingDirtyTrick lDirtyTrickEnding =
                lpDirtyTrickEndingQueue->GetEvent(liIndex);
            BrnGui::GuiDirtyTrickEndedEvent lGuiDirtyTrickEndedEvent;
            lGuiDirtyTrickEndedEvent.meAggressorActiveRaceCarIndex = lDirtyTrickEnding.meAggressorActiveRaceCarIndex;
            lGuiDirtyTrickEndedEvent.meVictimActiveRaceCarIndex    = lDirtyTrickEnding.meVictimActiveRaceCarIndex;
            lGuiDirtyTrickEndedEvent.meTrickType                   = lDirtyTrickEnding.meTrickType;
            lGuiDirtyTrickEndedEvent.mbSurvived                    = lDirtyTrickEnding.mbSurvived;  // `lbz 0x7c` -> `stb 0x6c`
            mGuiModule.AddGuiEvent(lGuiDirtyTrickEndedEvent, lpGuiInput);                 // 181 / 16
        }

        for (liIndex = 0; liIndex < liOvertakeLength; ++liIndex)
        {
            const BrnGameState::GameStateToGuiOvertakeEvent lOvertake =
                lpOvertakeQueue->GetEvent(liIndex);
            BrnGui::GuiOvertakeEvent lGuiOvertakeEvent;
            lGuiOvertakeEvent.muNewPosition        = lOvertake.mu8NewPosition;          // rec +0 -> +4 (`stb`)
            lGuiOvertakeEvent.meActiveRaceCarIndex = lOvertake.meActiveRaceCarIndex;    // rec +4 -> +0
            mGuiModule.AddGuiEvent(lGuiOvertakeEvent, lpGuiInput);                        // 371 / 8
        }

        for (liIndex = 0; liIndex < liFinishRaceLength; ++liIndex)
        {
            const BrnGameState::GameStateToGuiFinishedRaceEvent lFinishRace =
                lpFinishRaceQueue->GetEvent(liIndex);
            BrnGui::GuiFinishRaceEvent lGuiFinishRaceEvent;
            lGuiFinishRaceEvent.meFinishType         = lFinishRace.meFinishType;         // rec +0 -> +4
            lGuiFinishRaceEvent.meActiveRaceCarIndex = lFinishRace.meActiveRaceCarIndex; // rec +4 -> +0
            mGuiModule.AddGuiEvent(lGuiFinishRaceEvent, lpGuiInput);                      // 372 / 8
        }

        for (liIndex = 0; liIndex < liTookLeadLength; ++liIndex)
        {
            const BrnGameState::GameStateToGuiTookLeadEvent lTookLeadEvent =
                lpTookLeadEventQueue->GetEvent(liIndex);
            BrnGui::GuiTookLeadEvent lGuiTookLeadEvent;
            lGuiTookLeadEvent.meLeadActiveRaceCarIndex = lTookLeadEvent.meActiveRaceCarIndex;  // rec +8 -> +8
            lGuiTookLeadEvent.mOfflineRivalCarID       = lTookLeadEvent.mOfflineRivalCarID;    // rec +0 -> +0
            mGuiModule.AddGuiEvent(lGuiTookLeadEvent, lpGuiInput);                        // 484 / 16
        }

        for (liIndex = 0; liIndex < liTookLastLength; ++liIndex)
        {
            const BrnGameState::GameStateToGuiTookLastEvent lTookLastEvent =
                lpTookLastEventQueue->GetEvent(liIndex);
            BrnGui::GuiTookLastEvent lGuiTookLastEvent;
            lGuiTookLastEvent.meLastActiveRaceCarIndex = lTookLastEvent.meActiveRaceCarIndex;  // rec +8 -> +8
            lGuiTookLastEvent.mOfflineRivalCarID       = lTookLastEvent.mOfflineRivalCarID;    // rec +0 -> +0
            mGuiModule.AddGuiEvent(lGuiTookLastEvent, lpGuiInput);                        // 485 / 16
        }

        for (liIndex = 0; liIndex < liOnTailQueueLength; ++liIndex)
        {
            const BrnGameState::GameStateToGuiOnTailEvent lOnTailEvent =
                lpOnTailEventQueue->GetEvent(liIndex);
            BrnGui::GuiNetworkPlayerOnTailEvent lGuiOnTailEvent;
            lGuiOnTailEvent.meOnTailActiveRaceCarIndex = lOnTailEvent.meOnTailActiveRaceCarIndex;  // rec +8 -> +8
            lGuiOnTailEvent.mOfflineRivalCarID         = lOnTailEvent.mOfflineRivalCarID;          // rec +0 -> +0
            mGuiModule.AddGuiEvent(lGuiOnTailEvent, lpGuiInput);                          // 486 / 16
        }

    }

    // =========================================================================
    // TranslateTakedownsToGuiEvents
    //
    // For each record in the game-state output's TakedownEvent output queue, synthesise a
    // takedown GUI event and push it into the GUI module's input buffer. A record is a HARD
    // takedown (BrnGui::GuiTakedownEvent, id 363 / 40 bytes) when the record's VICTIM index
    // equals the player's active race-car index, or when the soft-takedown-display flag bit is
    // clear; otherwise it is a SOFT takedown (BrnGui::GuiSoftTakedownEvent, id 364 / 32 bytes),
    // which carries the same leading five fields plus the two status bytes pulled forward to
    // +0x1C/+0x1D and no chain/multiple counts.
    //
    // Both arms are transcribed store-for-store off the console body, whose source image is the
    // queue element copied out whole (5 qwords == sizeof(BrnGameState::TakedownEvent)). The hard
    // arm's two extra stores CROSS: event miTakedownChainCount takes record +0x20 and event
    // miMultipleTakedownCount takes record +0x1C -- the record's multiple count precedes its
    // chain count, the event's does not.
    //
    // Branch polarity read off the assembly and NOT the pseudocode: compare the record's victim
    // index against the player index, equal -> HARD; otherwise load the 64-bit display-flag word,
    // mask bit 33, and take HARD when the masked value is ZERO. SOFT happens only when the record
    // is not the player's AND the display bit is SET.
    //
    // The queue arrives typed: it is the same payload BridgeGameStateToWorld already names, the
    // committed CgsModule::EventQueue<BrnGameState::TakedownEvent, 8>, reached through its
    // BaseEventQueue<TakedownEvent> base. The one cross-home cast the caller still needs (the
    // output buffer's accessor returns the forward-declared TakedownEventOutputQueueType) lives at
    // the call site, with the same documented note the world bridge carries.
    //
    // NO ENTRY GUARD, DELIBERATELY. The console body has neither an assert nor a null test: its
    // prologue loads the queue length and falls straight into the ble-exit. The
    // "lpGameStateOutput->GetTakedownEventOutputQueue()" assert belongs to the CALLER, which fires
    // it on the queue accessor's return immediately before this call -- so it must land at the
    // call site, not here.
    // =========================================================================
    void BrnGameModule::TranslateTakedownsToGuiEvents(
        CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput,
        const CgsModule::BaseEventQueue<BrnGameState::TakedownEvent>* lpTakedownQueue,
        s32 liPlayerActiveRaceCarIndex)
    {
        const s32 liNoTakedowns = lpTakedownQueue->GetLength();

        for (s32 liIndex = 0; liIndex < liNoTakedowns; ++liIndex)
        {
            // ARTIST 0x823E1C90..0x823E1CA0 copies the 40-byte request before testing it.
            const BrnGameState::TakedownEvent lTakedown = lpTakedownQueue->GetEvent(liIndex);

            if (lTakedown.meVictimIndex != liPlayerActiveRaceCarIndex &&
                mGameStateModule.GetModeManager()->GetCurrentGameModeParams()->GetFlag(
                    BrnGameState::GameModeParams::KU_FLAG_ENFORCE_SOFT_TAKEDOWNS))
            {
                BrnGui::GuiSoftTakedownEvent lGuiSoftTakedownEvent;
                lGuiSoftTakedownEvent.meAggressorIndex = lTakedown.meAggressorIndex;
                lGuiSoftTakedownEvent.mAggressorCarID = lTakedown.mAggressorCarID;
                lGuiSoftTakedownEvent.mVictimCarID = lTakedown.mVictimCarID;
                lGuiSoftTakedownEvent.meTakedownType = lTakedown.meType;
                lGuiSoftTakedownEvent.mbMarkedManTakeDown = lTakedown.mbMarkedManTakeDown;
                lGuiSoftTakedownEvent.mbSettledScore = lTakedown.mbSettledScore;
                lGuiSoftTakedownEvent.meVictimIndex = lTakedown.meVictimIndex;
                mGuiModule.AddGuiEvent(lGuiSoftTakedownEvent, lpGuiInput);
            }
            else
            {
                BrnGui::GuiTakedownEvent lGuiTakedownEvent;
                lGuiTakedownEvent.meVictimIndex = lTakedown.meVictimIndex;
                lGuiTakedownEvent.meAggressorIndex = lTakedown.meAggressorIndex;
                lGuiTakedownEvent.mAggressorCarID = lTakedown.mAggressorCarID;
                lGuiTakedownEvent.mVictimCarID = lTakedown.mVictimCarID;
                lGuiTakedownEvent.meTakedownType = lTakedown.meType;
                lGuiTakedownEvent.mbMarkedManTakeDown = lTakedown.mbMarkedManTakeDown;
                lGuiTakedownEvent.mbSettledScore = lTakedown.mbSettledScore;
                lGuiTakedownEvent.miTakedownChainCount = lTakedown.miTakedownChainCount;
                lGuiTakedownEvent.miMultipleTakedownCount = lTakedown.miMultipleTakedownCount;
                mGuiModule.AddGuiEvent(lGuiTakedownEvent, lpGuiInput);
            }
        }
    }

} // namespace BrnGame


#include "GameSource/Game/BrnGameModule.hpp"
#include "GameSource/Game/GameBridgeGameStateToX.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/System/Input/CgsInputModuleIO.h"  // CgsInput::InputIO::PostWorldInputBuffer / BaseInputEvent
#include "GameSource/Resource/BrnGameDataModuleIO.h"               // GameDataIO::InputBuffer (BridgeGameStateToResource)

namespace BrnGame
{
    // DWARF GameBridgeGameStateToX.cpp:4768. ARTIST holds no standalone copy: LoadGameState2 @0x823EF4D8 expands it with
    // the input write-locked and the game-state output read-locked.
    void BrnGameModule::BridgeGameStateToResource(BrnResource::GameDataIO::InputBuffer* lpGDMInput,
                                                  const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutput)
    {
        lpGDMInput->AppendRequestInterface(lpGameStateOutput->GetResourceRequestInterface());
    }

    // =========================================================================
    // BridgeGameStateToController
    // Merge the game-state output's input-bind / input-unbind REQUEST queues into the input
    // module's post-world input buffer: PostBindRequest per queued bind, PostUnbindRequest per
    // queued unbind. When either queue produced any work, stamp miInputModuleState with the
    // bind (3) / unbind (6) sentinel. Called by DoUpdate_InputPostWorld.
    //
    // ARTIST 0x823B9CD8 reads the GameStateToControllerInterface under the output read lock.
    // =========================================================================
    void BrnGameModule::BridgeGameStateToController(
        CgsInput::InputIO::PostWorldInputBuffer* lpControllerInput,
        const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutput)
    {
        const CgsInput::InputIO::PostWorldInputBuffer::BindRequestQueue* lpGameStateInputBindRequestQueue =
            lpGameStateOutput->GetGameStateToControllerInterface()->GetBindRequestQueue();
        const CgsInput::InputIO::PostWorldInputBuffer::UnBindRequestQueue* lpGameStateInputUnbindRequestQueue =
            lpGameStateOutput->GetGameStateToControllerInterface()->GetUnBindRequestQueue();

        CGS_ASSERT_AT(lpGameStateInputBindRequestQueue != 0, "lpGameStateInputBindRequestQueue", CGS_ARTIST_FILE, 5055);
        CGS_ASSERT_AT(lpGameStateInputUnbindRequestQueue != 0, "lpGameStateInputUnbindRequestQueue", CGS_ARTIST_FILE, 5056);

        // ARTIST 0x823C0B8C and 0x823C0BF0 copy each request before posting.
        s32 liIndex;
        for (liIndex = 0; liIndex < lpGameStateInputBindRequestQueue->GetLength(); ++liIndex)
        {
            CgsInput::InputIO::BaseInputEvent lBindRequest = lpGameStateInputBindRequestQueue->GetEvent(liIndex);
            lpControllerInput->PostBindRequest(lBindRequest.miPlayer, lBindRequest.miPort);
        }
        if (lpGameStateInputBindRequestQueue->GetLength() > 0)
            miInputModuleState = E_INPUTBINDSTATE_BIND_REQUESTED;

        for (liIndex = 0; liIndex < lpGameStateInputUnbindRequestQueue->GetLength(); ++liIndex)
        {
            CgsInput::InputIO::BaseInputEvent lUnbindRequest = lpGameStateInputUnbindRequestQueue->GetEvent(liIndex);
            lpControllerInput->PostUnbindRequest(lUnbindRequest.miPlayer);
        }
        if (lpGameStateInputUnbindRequestQueue->GetLength() > 0)
            miInputModuleState = E_INPUTBINDSTATE_UNBIND_REQUESTED;
    }

} // namespace BrnGame


#include "GameSource/Gui/Events/BrnGuiEventRoadRuleData.h"
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameSource/Game/GameBridgeGameStateToX.h"                // PushGuiEvent<T>

#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsID.h"                     // CgsID / CgsIDCompress
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                    // GuiEventJunctionInfo, GuiEventRunFsm
#include "GameSource/GameState/BrnGameActions.h"                   // the action payload homes
#include "GameSource/GameState/BrnGameStateModuleIO.h"             // OutputBuffer
#include "GameSource/GameState/BrnGameStateSharedIO.h"             // EGameModeType
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h"  // GameModeParams
#include "GameShared/GameClasses/Gui/CgsGuiModuleIO.h"             // InputBuffer::GetGuiEvents()
#include "GameShared/GameClasses/Development/Log/CgsLog.h"         // CgsDev::Log::gpDebugPrint
#include "GameSource/GameState/StreetData/BrnGameStateStreetManager.h"  // KI_MAX_CHALLENGES
#include <cstring>                                                 // memset / memcpy



#include "GameSource/Game/BrnGameModule.hpp"
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"   // RootInputBuffer + the interface twins
#include "GameSource/GameState/BrnGameStateModuleIO.h"      // GameStateModuleIO::OutputBuffer accessors

namespace BrnGame
{
    // @ 0x823CDE50 (bodied 2026-08-25, faithful-audio-engine phase C3b). The
    // game-state -> sound input bridge (the caller holds the game-state output's
    // read lock + the sound input's write lock):
    //   [1] the 13312 game-action queue append (both ends are the same
    //       VariableEventQueue<13312,16> instantiation -- the console append
    //       symbol pins them; the root side's GetGameActionQueue write accessor).
    //   [2] the three interface installs -- game-mode (+176344), scoring
    //       (+173240), online-scoring (+175976), each opaque view cast onto its
    //       root-side twin (same console record, spans match).
    //   [3] the UpdateInfo byte: actual current/previous stall flags at9A0628/27.
    void BrnGameModule::BridgeGameStateToSound(
        BrnSound::Module::Io::RootInputBuffer* lpSoundInputBuffer,
        const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutputBuffer)
    {
        typedef BrnSound::Module::Io::RootInputBuffer RootIn;

        lpSoundInputBuffer->GetGameActionQueue().Append(
            *lpGameStateOutputBuffer->GetGameActionQueue());

        lpSoundInputBuffer->SetGameModeInterface(
            reinterpret_cast<const RootIn::GameModeOutputInterface*>(
                lpGameStateOutputBuffer->GetGameModeOutputInterface()));
        lpSoundInputBuffer->SetScoringInterface(
            reinterpret_cast<const RootIn::ScoringOutputInterface*>(
                lpGameStateOutputBuffer->GetScoringOutputInterface()));
        lpSoundInputBuffer->SetOnlineScoringInterface(
            reinterpret_cast<const RootIn::OnlineScoringOutputInterface*>(
                lpGameStateOutputBuffer->GetOnlineScoringOutputInterface()));

        RootIn::UpdateInfo lUpdateInfo;
        lUpdateInfo.mData[0] = (mbStalled || mbPrevStalled) ? 1 : 0;
        lpSoundInputBuffer->SetUpdateInfo(&lUpdateInfo);
    }
}


#include "GameShared/GameClasses/Containers/CgsArray.h"
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameSource/Game/GameBridgeGameStateToX.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // original formatted rivalry assertions
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"               // BrnGui::GuiAutosaveRequestEvent (id 356)
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                    // BrnGui::StuntType / GuiEventStunt*
#include "GameSource/Gui/Events/BrnGuiEventRankProgressResponse.h" // GuiEventRankProgressResponse (case 181)
#include "GameSource/Gui/Events/BrnGuiEventStatsResponse.h"        // GuiEventStatsResponse (case 180)
#include "GameSource/GameState/SharedIO/BrnGameActionData.h"        // GameStateModuleIO::GameStats (the case-180 record)
#include "GameSource/GameState/Progression/BrnProgressionManager.h" // ProgressionManager / Profile (case 180)
#include "SharedClasses/Trigger/BrnGenericRegion.h"                  // GenericRegion::Type (the drive-thru set query)
#include "GameSource/GameState/BrnGameActions.h"                   // the action payload homes
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"         // InviteOrJoinParams (action 92)
#include "GameSource/GameState/BrnGameStateModuleIO.h"             // OutputBuffer / GameActionQueue
#include "GameShared/GameClasses/Gui/CgsGuiModuleIO.h"             // InputBuffer::GetGuiEvents()
#include "GameShared/GameClasses/Gui/CgsGuiModule.h"               // streaming handshake publishers
#include "GameShared/GameClasses/Development/Log/CgsLog.h"         // CgsDev::Log::gpDebugPrint
#include "GameSource/Gui/Events/BrnGuiChallengeEvents.h"           // GUI 574 / 576 / 577 (free-burn challenge arms)
#include "GameShared/GameClasses/System/Timer/CgsTime.h"           // CgsSystem::Time (the action-152 record)
#include "GameSource/GameState/ModeManager/BrnModeManager.h"                          // ModeManager::GetScoringSystem (case 279)
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"                // ScoringSystem::GetCrashScorer (case 279)
#include "GameSource/GameState/ModeManager/Scoring/BrnCrashModeScoringRecentCrash.h"  // CrashModeScoring (case 279)
#include "GameSource/GameState/ModeManager/Hud/BrnHUDMessageLogic.h"                  // HUDMessageLogic::ComboPerformedMessage (case 133)
#include <cstring>                                                 // memset/strncpy (the 537 ticker record)

namespace BrnGame
{

    // =========================================================================
    // ⭐ [gateui] BrnGameModule::MapStuntEnumsFromGameplayToGui  @ X360 0x823AA4A8
    //
    // The gameplay-side StuntElementType -> BrnGui::StuntType map. Asm-exact
    // (@0x823AA4B8..0x823AA57C): `cmplwi r27,1 / blt -> 0 / beq -> 1 / cmplwi r27,3 /
    // blt -> 2` and otherwise the streamed assert then `li r3,3`. An UNSIGNED compare, so a
    // negative gameplay value takes the assert arm, not the `< 1` one.
    // The assert text is built with the offending value streamed in
    // ("Invalid Stunt Enum : " << v << "\n") at GameBridgeGameStateToX.cpp:404.
    // It is a non-static member whose body never touches `this` -- reproduced as declared.
    // =========================================================================
    BrnGui::StuntType BrnGameModule::MapStuntEnumsFromGameplayToGui(u32 leGamestateStunt) const
    {
        switch (leGamestateStunt)
        {
        default:
            CGS_FAIL_STREAM_AT("Invalid Stunt Enum : " << leGamestateStunt << "\n", CGS_ARTIST_FILE, 404);
            return BrnGui::E_STUNTTYPE_COUNT;
        case 2:
            return BrnGui::E_STUNTTYPE_STUNT;
        case 1:
            return BrnGui::E_STUNTTYPE_SMASH;
        case 0:
            return BrnGui::E_STUNTTYPE_JUMP;
        }
    }

    // ARTIST 0x823E9CE0. DWARF names every local; the cases stand in source order (their assert lines and ARTIST's
    // case order agree with the PS3 line table).
    void BrnGameModule::TranslateGameActionsToGuiEvents(
        CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput,
        const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutput)
    {
        using namespace BrnGameState::GameStateModuleIO;
        using namespace BrnGui;

        CGS_ASSERT_AT(lpGuiInput != 0, "lpGuiInput", CGS_ARTIST_FILE, 754);
        CGS_ASSERT_AT(lpGameStateOutput != 0, "lpGameStateOutput", CGS_ARTIST_FILE, 755);

        const GameActionQueue& lGameActionQueue = *lpGameStateOutput->GetGameActionQueue();
        const ScoringOutputInterface& lScoringOutput = *lpGameStateOutput->GetScoringOutputInterface();

        GuiEventUpdateSatNav lUpdateSatNav;
        lUpdateSatNav.miNumIcons = 0;

        const CgsModule::Event* lpAction;
        s32 liActionId;
        s32 liActionSize;

        liActionId = lGameActionQueue.GetFirstEvent(&lpAction, &liActionSize);
        while (lpAction != 0)
        {
            switch (liActionId)
            {
            case E_ACTION_DRIVE_THRU_JUNK_YARD:
            {
                const DriveThruJunkYardAction* lpDriveThruAction = reinterpret_cast<const DriveThruJunkYardAction*>(lpAction);
                GuiEnteredJunkyard lEnteredJunkyardEvent;
                lEnteredJunkyardEvent.mbIsInJunkyard = lpDriveThruAction->mbIsInJunkYard;
                mGuiModule.AddGuiEvent(lEnteredJunkyardEvent, lpGuiInput);
                break;
            }

            case E_ACTION_CAR_SELECT_TRANSITION_IN:
            {
                const CarSelectTransitionInAction* lpCarSelectAction = reinterpret_cast<const CarSelectTransitionInAction*>(lpAction);
                if (lpCarSelectAction->mbStart)
                {
                    if (lpCarSelectAction->mbUnlockingCars)
                    {
                        GuiCarUnlockStartEvent lCarUnlockStartEvent;
                        mGuiModule.AddGuiEvent(lCarUnlockStartEvent, lpGuiInput);
                    }
                }
                break;
            }

            case E_ACTION_CAR_SELECT_START_GUI_ON_GAME_START:
            {
                GuiCarSelectStartEvent lCarSelectEvent;
                lCarSelectEvent.meCarSelectType = E_CAR_SELECT_TYPE_JUNKYARD;
                mGuiModule.AddGuiEvent(lCarSelectEvent, lpGuiInput);
                break;
            }

            case E_ACTION_CAR_SELECT_READY:
            {
                const CarSelectReadyAction* lpCarSelectReadyAction = reinterpret_cast<const CarSelectReadyAction*>(lpAction);
                GuiCarSelectStartEvent lCarSelectEvent;
                lCarSelectEvent.meCarSelectType = static_cast<ECarSelectType>(lpCarSelectReadyAction->miCarSelectFlow);
                mGuiModule.AddGuiEvent(lCarSelectEvent, lpGuiInput);
                break;
            }

            case E_ACTION_CAR_SELECT_PAUSED_IN_CAR_SELECT:
            {
                GuiPausedInCarSelectEvent lPausedInCarSelectEvent;
                mGuiModule.AddGuiEvent(lPausedInCarSelectEvent, lpGuiInput);
                break;
            }

            case E_ACTION_CAR_SELECT_ONLINE_TIME_LEFT:
            {
                const CarSelectOnlineTimeLeftAction* lpCarSelectAction = reinterpret_cast<const CarSelectOnlineTimeLeftAction*>(lpAction);
                GuiCarSelectOnlineTimeLeftEvent lCarSelectEvent;
                lCarSelectEvent.mfTimeLeft = lpCarSelectAction->mfTimeLeft;
                mGuiModule.AddGuiEvent(lCarSelectEvent, lpGuiInput);
                break;
            }

            case E_ACTION_CAR_SELECT_ONLINE_END:
            {
                GuiCarSelectOnlineEndEvent lCarSelectEvent;
                mGuiModule.AddGuiEvent(lCarSelectEvent, lpGuiInput);
                break;
            }

            case E_ACTION_PLAYER_CAR_COLOUR_RESPONSE:
            {
                const PlayerCarColourResponseAction* lpPlayerCarColourResponseAction = reinterpret_cast<const PlayerCarColourResponseAction*>(lpAction);
                GuiPlayerCarColourResponse lPlayerCarColourResponse;
                lPlayerCarColourResponse.muColourIndex = lpPlayerCarColourResponseAction->muColourIndex;
                lPlayerCarColourResponse.muPaletteIndex = lpPlayerCarColourResponseAction->muPaletteIndex;
                mGuiModule.AddGuiEvent(lPlayerCarColourResponse, lpGuiInput);
                break;
            }

            case E_ACTION_UPDATE_PLAYER_MEDALS:
            {
                const UpdatePlayerMedalsAction* lpMedalAction = reinterpret_cast<const UpdatePlayerMedalsAction*>(lpAction);
                GuiEventMedalUpdate lMedalUpdateEvent;
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "Medals update: " << lpMedalAction->muGoldMedals << ", " << lpMedalAction->muSilverMedals << ", " << lpMedalAction->muBronzeMedals << "\n";
                lMedalUpdateEvent.mu16NumGoldMedals = lpMedalAction->muGoldMedals;
                lMedalUpdateEvent.mu16NumSilverMedals = lpMedalAction->muSilverMedals;
                lMedalUpdateEvent.mu16NumBronzeMedals = lpMedalAction->muBronzeMedals;
                lMedalUpdateEvent.mu16NumGoldsToNextReward = lpMedalAction->muNumMedalsToNextRank;
                mGuiModule.AddGuiEvent(lMedalUpdateEvent, lpGuiInput);
                break;
            }

            case E_ACTION_EVENT_AT_JUNCTION_AVAILABLE:
            {
                const JunctionInfoAction* lpJunctionInfoAction = reinterpret_cast<const JunctionInfoAction*>(lpAction);
                GuiEventJunctionInfo lJunctionInfoEvent;
                lJunctionInfoEvent.mbOnEntry = lpJunctionInfoAction->mbOnEntry;
                lJunctionInfoEvent.meGameModeType = lpJunctionInfoAction->meGameModeType;
                lJunctionInfoEvent.mi8Difficulty = lpJunctionInfoAction->mi8Difficulty;
                lJunctionInfoEvent.mi8MedalAchieved = lpJunctionInfoAction->mi8MedalAchieved;
                lJunctionInfoEvent.mbCanEnterEvent = lpJunctionInfoAction->mbCanEnterEvent;
                lJunctionInfoEvent.mbEventUnlocked = lpJunctionInfoAction->mbEventUnlocked;
                lJunctionInfoEvent.mSpecialEventCarId = lpJunctionInfoAction->mSpecialEventCarId;
                lJunctionInfoEvent.mbSpecificCarEventValid = lpJunctionInfoAction->mbSpecificCarEventValid;
                lJunctionInfoEvent.miEventID = lpJunctionInfoAction->muEventJunctionID;
                lJunctionInfoEvent.mbIsNewlyDiscovered = lpJunctionInfoAction->mbIsNewlyDiscovered;
                lJunctionInfoEvent.mbIsAutoUnlockedChallenge = lpJunctionInfoAction->mbIsAutoUnlockedChallenge;
                mGuiModule.AddGuiEvent(lJunctionInfoEvent, lpGuiInput);
                break;
            }

            case E_ACTION_PAUSE_SIMULATION:
            {
                GuiGamePausedEvent lGuiGamePausedEvent;
                lGuiGamePausedEvent.mbGamePaused = true;
                mGuiModule.AddGuiEvent(lGuiGamePausedEvent, lpGuiInput);
                break;
            }

            case E_ACTION_UNPAUSE_SIMULATION:
            {
                GuiGamePausedEvent lGuiGamePausedEvent;
                lGuiGamePausedEvent.mbGamePaused = false;
                mGuiModule.AddGuiEvent(lGuiGamePausedEvent, lpGuiInput);
                break;
            }

            case E_ACTION_UNPAUSE_ONLINE:
            {
                GuiEventShowHideHud lShowHideHud;
                lShowHideHud.mbShow = true;
                mGuiModule.AddGuiEvent(lShowHideHud, lpGuiInput);
                break;
            }

            case E_ACTION_GAME_TRAINING:
            {
                const GameTrainingAction* lpTrainingAction = reinterpret_cast<const GameTrainingAction*>(lpAction);
                if (lpTrainingAction->meTrainingType < 77)
                {
                    const char* lpcStringId;
                    lpcStringId = ConvertTrainingTypeToStringId(lpTrainingAction->meTrainingType);
                    if (lpcStringId != 0)
                    {
                        GuiEventTickerCustomMessage lTickerMessage;
                        lTickerMessage.Construct(false, true, true, false);
                        lTickerMessage.AddString(lpcStringId, GuiEventTickerCustomMessage::E_STRINGTYPE_STRINGID);
                        mGuiModule.AddGuiEvent(lTickerMessage, lpGuiInput);
                    }
                }
                break;
            }

            case E_ACTION_PLAYER_REACHED_ROAD_RAGE_TARGET:
            {
                GuiEventPlayerReachedRoadRageTarget lGuiEventPlayerReachedRoadRageTarget;
                mGuiModule.AddGuiEvent(lGuiEventPlayerReachedRoadRageTarget, lpGuiInput);
                break;
            }

            case E_ACTION_SET_IN_MODE_START_REGION:
            {
                const SetInModeStartRegionAction* lpStartRegionAction = reinterpret_cast<const SetInModeStartRegionAction*>(lpAction);
                GuiEventEnterEventStartLocation lEnterStartLocation;
                if (lpStartRegionAction->mbInModeStartRegion)
                {
                    lEnterStartLocation.meEnterLeave = GuiEventEnterEventStartLocation::E_ENTERLEAVE_ENTER;
                    lEnterStartLocation.mLandmarkIndex = lpStartRegionAction->mCurrentLandmarkIndex;
                }
                else
                {
                    lEnterStartLocation.meEnterLeave = GuiEventEnterEventStartLocation::E_ENTERLEAVE_LEAVE;
                    lEnterStartLocation.mLandmarkIndex = BrnGameState::K_INVALID_LANDMARK;
                }
                mGuiModule.AddGuiEvent(lEnterStartLocation, lpGuiInput);
                break;
            }

            case E_ACTION_SHOW_MODE_RESULTS:
            {
                const ShowModeResultsAction* lpModeResultsAction = reinterpret_cast<const ShowModeResultsAction*>(lpAction);
                bool lbSendOfflinePostEventData = IsShowtimeGameMode(lpModeResultsAction->meGameModeType);
                if (lpModeResultsAction->mbIsOnlinePostEvent)
                {
                    GuiEventTriggerOnlinePostEvent lTriggerOnlinePostEvent;
                    lTriggerOnlinePostEvent.mbTimedOut = lpModeResultsAction->mu8FieldE1;
                    mGuiModule.AddGuiEvent(lTriggerOnlinePostEvent, lpGuiInput);
                }
                else
                {
                    GuiEventTriggerOfflinePostEvent lTriggerOfflinePostEvent;
                    mGuiModule.AddGuiEvent(lTriggerOfflinePostEvent, lpGuiInput);
                    lbSendOfflinePostEventData = true;
                }

                if (lbSendOfflinePostEventData)
                {
                    GuiEventOfflinePostEvent lOfflinePostEvent;
                    CGS_ASSERT_AT(lScoringOutput.mePlayerRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "lScoringOutput.mePlayerRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 1016);
                    CGS_ASSERT_AT(lScoringOutput.mePlayerRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "lScoringOutput.mePlayerRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 1017);
                    CGS_ASSERT_AT(lScoringOutput.mabValid[lScoringOutput.mePlayerRaceCarIndex], "lScoringOutput.mabValid[lScoringOutput.mePlayerRaceCarIndex]", CGS_ARTIST_FILE, 1018);
                    lOfflinePostEvent.mPostEventData.miPlayerFinishPosition = static_cast<s8>(lpModeResultsAction->miFinishPosition);
                    lOfflinePostEvent.mPostEventData.meFinishedGameModeType = lpModeResultsAction->meGameModeType;
                    lOfflinePostEvent.mPostEventData.mfDistanceTravelled = lpModeResultsAction->mfField18;
                    lOfflinePostEvent.mPostEventData.miModeScore = lpModeResultsAction->miField08;
                    lOfflinePostEvent.mPostEventData.mfTime = lpModeResultsAction->mfField0C;
                    lOfflinePostEvent.mPostEventData.miBaseScore = lpModeResultsAction->miField10;
                    lOfflinePostEvent.mPostEventData.miScoreMultiplier = lpModeResultsAction->miField14;
                    lOfflinePostEvent.mPostEventData.maCarsToUnlockFromSpecialEvent.Construct();
                    lOfflinePostEvent.mPostEventData.mbPlayerWon = lpModeResultsAction->mu8FieldE0;
                    lOfflinePostEvent.mPostEventData.mbCrashedOut = lpModeResultsAction->mu8FieldE2;
                    lOfflinePostEvent.mPostEventData.mbTimedOut = lpModeResultsAction->mu8FieldE1;
                    lOfflinePostEvent.mPostEventData.mbEliminated = lpModeResultsAction->mu8FieldE3;
                    lOfflinePostEvent.mPostEventData.mbCountsTowardsProgression = lpModeResultsAction->mu8FieldDA;
                    if (lpModeResultsAction->mbHasBlock58)
                    {
                        lOfflinePostEvent.mPostEventData.maCarsToUnlockFromSpecialEvent = lpModeResultsAction->laCarsToUnlockFromSpecialEvent;
                    }
                    lOfflinePostEvent.mPostEventData.mbHasUnlockedFreeCar = lpModeResultsAction->mbHasField40;
                    if (lpModeResultsAction->mbHasField40)
                    {
                        lOfflinePostEvent.mPostEventData.mNewlyUnlockedFreeCarID = lpModeResultsAction->mu64Field40;
                    }
                    lOfflinePostEvent.mPostEventData.mbHasRankedUp = lpModeResultsAction->mu8FieldDC;
                    lOfflinePostEvent.mPostEventData.miPlayerOldRank = lpModeResultsAction->miField48;
                    lOfflinePostEvent.mPostEventData.miPlayerNewRank = lpModeResultsAction->miField4C;
                    lOfflinePostEvent.mPostEventData.mbCompletedLastRank = lpModeResultsAction->mu8FieldDB;
                    lOfflinePostEvent.mPostEventData.mNewlyUnlockedRivalID = lpModeResultsAction->mu64FieldC8;
                    mGuiModule.AddGuiEvent(lOfflinePostEvent, lpGuiInput);
                }

                if (!lpModeResultsAction->mbIsOnlinePostEvent)
                {
                    GuiAutosaveRequestEvent lAutosaveEvent;
                    mGuiModule.AddGuiEvent(lAutosaveEvent, lpGuiInput);
                }

                GuiSetEasyDriveNotAllowedEvent lAllow;
                lAllow.mbAllowed = false;
                mGuiModule.AddGuiEvent(lAllow, lpGuiInput);
                break;
            }

            case E_ACTION_ROAD_RAGE_PLAYER_DAMAGE:
            {
                const RoadRagePlayerDamageAction* lpRoadRagePlayerDamageAction = reinterpret_cast<const RoadRagePlayerDamageAction*>(lpAction);
                GuiEventRoadRagePlayerDamage lGuiEventRoadRagePlayerDamage;
                lGuiEventRoadRagePlayerDamage.mbOneMoreCrashToTotalled = lpRoadRagePlayerDamageAction->mbOneMoreCrashToTotalled;
                lGuiEventRoadRagePlayerDamage.mbPlayerTotalled = lpRoadRagePlayerDamageAction->mbPlayerTotalled;
                lGuiEventRoadRagePlayerDamage.mfHowCloseToTotalled = lpRoadRagePlayerDamageAction->mfHowCloseToTotalled;
                mGuiModule.AddGuiEvent(lGuiEventRoadRagePlayerDamage, lpGuiInput);
                break;
            }

            case E_ACTION_TROPHY_UNLOCK:
            {
                const TrophyUnlockAction* lpUnlockAction = reinterpret_cast<const TrophyUnlockAction*>(lpAction);
                GuiEventTrophyCarUnlock lUnlockEvent;
                lUnlockEvent.meUnlockType = lpUnlockAction->meUnlockType;
                lUnlockEvent.mTrophyCarID = lpUnlockAction->mCarToUnlock;
                mGuiModule.AddGuiEvent(lUnlockEvent, lpGuiInput);
                break;
            }

            case E_ACTION_STOP_MODE:
            {
                const StopModeAction* lpStopModeAction = reinterpret_cast<const StopModeAction*>(lpAction);
                GuiEventStopMode lGuiEventStopMode;
                lGuiEventStopMode.mbHasAborted = lpStopModeAction->mu8Field11;
                lGuiEventStopMode.mbIsLastRound = lpStopModeAction->mu8Field12;
                lGuiEventStopMode.mbAbortDueToDisconnects = lpStopModeAction->mu8Field13;
                lGuiEventStopMode.meStoppedGameModeType = lpStopModeAction->meGameModeType;
                lGuiEventStopMode.miNumConsecutiveLosses = lpStopModeAction->miField0C;
                mGuiModule.AddGuiEvent(lGuiEventStopMode, lpGuiInput);
                break;
            }

            case E_ACTION_QUIT_MODE_OFFLINE:
            {
                const QuitModeOfflineAction* lpQuitModeAction = reinterpret_cast<const QuitModeOfflineAction*>(lpAction);
                CGS_ASSERT_AT(lpQuitModeAction != 0, "lpQuitModeAction", CGS_ARTIST_FILE, 1128);
                if (!lpQuitModeAction->mbStartingFreeburnLobbyDueToPlayerJoin)
                {
                    GuiEventRunFsm lGuiEventRunFsm;
                    lGuiEventRunFsm.mFsmId = CgsIDCompress(KAPC_INGAME_FSM_NAMES[E_GUI_HUD_FREEBURN]);
                    lGuiEventRunFsm.meFsmToRun = E_GUI_HUD_FREEBURN;
                    lGuiEventRunFsm.meFlowToUse = E_GUIFLOW_HUD;
                    mGuiModule.AddGuiEvent(lGuiEventRunFsm, lpGuiInput);
                }
                break;
            }

            case E_ACTION_QUIT_MODE_ONLINE:
            {
                const QuitModeOnlineAction* lpQuitModeAction = reinterpret_cast<const QuitModeOnlineAction*>(lpAction);
                if (lpQuitModeAction->mbShowHUD)
                {
                    GuiEventRunFsm lGuiEventRunFsm;
                    lGuiEventRunFsm.mFsmId = CgsIDCompress(KAPC_INGAME_FSM_NAMES[E_GUI_HUD_FREEBURN]);
                    lGuiEventRunFsm.meFsmToRun = E_GUI_HUD_FREEBURN;
                    lGuiEventRunFsm.meFlowToUse = E_GUIFLOW_HUD;
                    if (lpQuitModeAction->mbInAJunkyard == true)
                    {
                        lGuiEventRunFsm.mInitialStateId = CgsIDCompress("PAUSED");
                    }
                    mGuiModule.AddGuiEvent(lGuiEventRunFsm, lpGuiInput);
                }
                break;
            }

            case E_ACTION_STOP_MODE_OFFLINE:
            {
                GuiEventRunFsm lGuiEventRunFsm;
                lGuiEventRunFsm.mFsmId = CgsIDCompress(KAPC_INGAME_FSM_NAMES[E_GUI_HUD_FREEBURN]);
                break;
            }

            case E_ACTION_FINISH_MODE_ONLINE:
            {
                const FinishModeOnlineAction* lpFinishAction = reinterpret_cast<const FinishModeOnlineAction*>(lpAction);
                if (IsShowtimeGameMode(lpFinishAction->meGameMode) && lpFinishAction->meNewGameMode != E_MODE_ONLINE_MODE_START)
                {
                    GuiEventRunFsm lGuiEventRunFsm;
                    lGuiEventRunFsm.meFsmToRun = E_GUI_HUD_EVENT;
                    lGuiEventRunFsm.mFsmId = CgsIDCompress(KAPC_INGAME_FSM_NAMES[E_GUI_HUD_EVENT]);
                    lGuiEventRunFsm.meFlowToUse = E_GUIFLOW_HUD;
                    mGuiModule.AddGuiEvent(lGuiEventRunFsm, lpGuiInput);
                }
                break;
            }

            case E_ACTION_FINISHED_MODE_RESULTS:
            {
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "***** GameBridgeGameStateToX found E_ACTION_FINISHED_MODE_RESULTS *****\n";
                GuiEventFinishedModeResults lGuiEventFinishedModeResults;
                mGuiModule.AddGuiEvent(lGuiEventFinishedModeResults, lpGuiInput);
                break;
            }

            case E_ACTION_SET_COUNTDOWN:
            {
                const SetCountdownAction* lpSetCountdownAction = reinterpret_cast<const SetCountdownAction*>(lpAction);
                s32 liCountdownDisplay = lpSetCountdownAction->miCountdownDisplay;
                GuiEventUpdateEventCountdown lCountdownEvent;
                lCountdownEvent.meEventCountdownStage = static_cast<GuiEventUpdateEventCountdown::ECountdownProgress>(liCountdownDisplay);
                mGuiModule.AddGuiEvent(lCountdownEvent, lpGuiInput);
                break;
            }

            case E_ACTION_CHECK_FOR_LOADING_SCREEN:
            {
                GuiEventCheckForLoadingScreen lCheckForLoadingScreenEvent;
                mGuiModule.AddGuiEvent(lCheckForLoadingScreenEvent, lpGuiInput);
                break;
            }

            case E_ACTION_PREPARE_FOR_MODE:
            {
                const PrepareForModeAction* lpPrepareForModeAction = reinterpret_cast<const PrepareForModeAction*>(lpAction);
                if (lpPrepareForModeAction->IsFirstPrepareForMode())
                {
                    GuiEventPrepareForModeStart lPrepareModeStart;
                    const BrnGameState::GameModeParams* lpParams = lpPrepareForModeAction->GetGameModeParams();
                    CGS_ASSERT_AT(lpParams != 0, "lpParams", CGS_ARTIST_FILE, 1258);

                    lPrepareModeStart.miCurrentRound = lpPrepareForModeAction->GetCurrentRound();
                    lPrepareModeStart.meGameModeType = lpParams->GetGameModeType();
                    lPrepareModeStart.mbIsOnline = lpParams->mbIsOnline;
                    lPrepareModeStart.muEventJunctionID = lpParams->muEventJunctionID;
                    lPrepareModeStart.muJunctionID = lpParams->muJunctionID;
                    lPrepareModeStart.mu8CheckpointCount = static_cast<u8>(lpParams->GetCheckpointCount());
                    lPrepareModeStart.mfModeTimeLimit = lpParams->mfModeTimeLimit;
                    lPrepareModeStart.miPursuitRivalTotalDamage = lpParams->miPursuitRivalTotalDamage;
                    lPrepareModeStart.mfNeedForBronze = lpParams->mfNeedForBronze;
                    lPrepareModeStart.mfNeedForSilver = lpParams->mfNeedForSilver;
                    lPrepareModeStart.mfNeedForGold = lpParams->mfNeedForGold;
                    lPrepareModeStart.mPursuedCarId = lpParams->mPursuedCarID;
                    lPrepareModeStart.mu8DifficultyLevel = lpParams->muDifficultyLevel;

                    if (lPrepareModeStart.mbIsOnline)
                    {
                        lPrepareModeStart.mu8CarCount = lpParams->miNumNetworkPlayers;
                        if (IsOnlineFreeBurnLobby(lpPrepareForModeAction->GetGameModeParams()->GetGameModeType()))
                        {
                            GuiOverlayWaitFinishRequest lPromptStartOfflineOverlayFinishRequest;
                            lPromptStartOfflineOverlayFinishRequest.Construct("GMStrOffline");
                            mGuiModule.AddGuiEvent(lPromptStartOfflineOverlayFinishRequest, lpGuiInput);
                        }
                    }
                    else
                    {
                        lPrepareModeStart.mu8CarCount = lpParams->miNumRivals;
                    }

                    if (IsShowtimeGameMode(lPrepareModeStart.meGameModeType))
                    {
                        GuiEventTickerClearMessages lGuiEventClearTicker;
                        lGuiEventClearTicker.mbForceFadeOut = false;
                        lGuiEventClearTicker.mbDeleteChallengeMessages = false;
                        mGuiModule.AddGuiEvent(lGuiEventClearTicker, lpGuiInput);
                    }

                    lPrepareModeStart.mi8RoadRageThreshold = static_cast<s8>(lpParams->miRoadRageThreshold);
                    lPrepareModeStart.mbOnlineLobbyTransition = lpPrepareForModeAction->IsMovingBetweenOnlineLobbyModes();

                    s32 liLandmark;
                    CGS_ASSERT_STREAM_AT(lpParams->GetCheckpointCount() <= 16, "Exceded landmark count", CGS_ARTIST_FILE, 1313);
                    for (liLandmark = 0; liLandmark < lpParams->GetCheckpointCount(); liLandmark++)
                    {
                        lPrepareModeStart.miLandmarkIndices[liLandmark] = lpParams->GetCheckpointData(liLandmark)->GetLandmarkIndex();
                        lPrepareModeStart.meDistricts[liLandmark] = static_cast<BrnWorld::EDistrict>(lpParams->GetCheckpointData(liLandmark)->GetDistrict());
                    }

                    mGuiModule.AddGuiEvent(lPrepareModeStart, lpGuiInput);

                    if (lPrepareModeStart.meGameModeType < E_MODE_ONLINE_MODE_START ||
                        (IsOnlineFreeBurnLobby(lpPrepareForModeAction->GetGameModeParams()->GetGameModeType()) &&
                         !lpPrepareForModeAction->GetStartingFreeburnLobbyDueToPlayerJoin() &&
                         !lpPrepareForModeAction->GetFinishedOnlineEvent()))
                    {
                        GuiEventRunFsm lGuiEventRunFsm;
                        lGuiEventRunFsm.mFsmId = CgsIDCompress(KAPC_INGAME_FSM_NAMES[E_GUI_HUD_EVENT]);
                        lGuiEventRunFsm.meFsmToRun = E_GUI_HUD_EVENT;
                        lGuiEventRunFsm.meFlowToUse = E_GUIFLOW_HUD;
                        mGuiModule.AddGuiEvent(lGuiEventRunFsm, lpGuiInput);
                    }

                    GuiSetEasyDriveNotAllowedEvent lAllow;
                    lAllow.mbAllowed = false;
                    mGuiModule.AddGuiEvent(lAllow, lpGuiInput);
                }
                break;
            }

            case E_ACTION_COMPLETED_STUNT:
            {
                const CompletedStuntAction* lpCompletedStuntAction = reinterpret_cast<const CompletedStuntAction*>(lpAction);
                CGS_ASSERT_AT(lpCompletedStuntAction != 0, "lpCompletedStuntAction != NULL", CGS_ARTIST_FILE, 1351);
                GuiCompletedStuntEvent lGuiCompletedStuntEvent;
                lGuiCompletedStuntEvent.muStuntActionComplete = lpCompletedStuntAction->muStuntActionComplete;
                lGuiCompletedStuntEvent.mfCompletedBarrelRollAngle = lpCompletedStuntAction->mfCompletedBarrelRollAngle;
                lGuiCompletedStuntEvent.mfCompletedAirSpinAngle = lpCompletedStuntAction->mfCompletedAirSpinAngle;
                lGuiCompletedStuntEvent.mfCompletedHandbreakTurnAngle = lpCompletedStuntAction->mfCompletedHandbreakTurnAngle;
                lGuiCompletedStuntEvent.mbSuccessfulLanding = lpCompletedStuntAction->mbSuccessfulLanding;
                lGuiCompletedStuntEvent.mfCompletedDriftTime = lpCompletedStuntAction->mfCompletedDriftTime;
                lGuiCompletedStuntEvent.mfCompletedDriftDistance = lpCompletedStuntAction->mfCompletedDriftDistance;
                lGuiCompletedStuntEvent.miCompletedBarrelRolls = lpCompletedStuntAction->miCompletedBarrelRolls;
                mGuiModule.AddGuiEvent(lGuiCompletedStuntEvent, lpGuiInput);
                break;
            }

            case E_ACTION_INPROGRESS_STUNT:
            {
                const InProgressStuntAction* lpInProgressStuntAction = reinterpret_cast<const InProgressStuntAction*>(lpAction);
                CGS_ASSERT_AT(lpInProgressStuntAction != 0, "lpInProgressStuntAction != NULL", CGS_ARTIST_FILE, 1372);
                GuiInProgressStuntEvent lGuiInProgressStuntEvent;
                lGuiInProgressStuntEvent.muStuntActionInProgress = lpInProgressStuntAction->muStuntActionInProgress;
                lGuiInProgressStuntEvent.mfInProgressBarrelRollAngle = lpInProgressStuntAction->mfInProgressBarrelRollAngle;
                lGuiInProgressStuntEvent.mfInProgressAirSpinAngle = lpInProgressStuntAction->mfInProgressAirSpinAngle;
                lGuiInProgressStuntEvent.mfInProgressHandbreakTurnAngle = lpInProgressStuntAction->mfInProgressHandbreakTurnAngle;
                lGuiInProgressStuntEvent.mfInProgressDriftTime = lpInProgressStuntAction->mfInProgressDriftTime;
                lGuiInProgressStuntEvent.mfInProgressDriftDistance = lpInProgressStuntAction->mfInProgressDriftDistance;
                mGuiModule.AddGuiEvent(lGuiInProgressStuntEvent, lpGuiInput);
                break;
            }

            case E_ACTION_START_MODE_INTRO:
            {
                const StartModeIntroAction* lpPreRaceAction = reinterpret_cast<const StartModeIntroAction*>(lpAction);
                s32 liRival;
                s32 liMsg;
                GuiEventPreRaceMessages lPreRaceMsg;
                lPreRaceMsg.Construct();
                s32 liNumberOfCarsToShow = lpPreRaceAction->mFlybyData.GetNumberOfCarsToShow();
                for (liRival = 0; liRival < liNumberOfCarsToShow; liRival++)
                {
                    const FlybyRivalData* lpRivalData = lpPreRaceAction->mFlybyData.GetCarFlybyData(liRival);
                    switch (lpRivalData->meMessageStyle)
                    {
                    case FlybyRivalData::E_MESSAGE_STYLE_BAD:
                        lPreRaceMsg.AddMessage(GuiEventPreRaceMessages::E_RELATIONSHIP_BAD, lpRivalData->mPlayerName.GetPlayerName());
                        break;
                    case FlybyRivalData::E_MESSAGE_STYLE_NEUTRAL:
                        lPreRaceMsg.AddMessage(GuiEventPreRaceMessages::E_RELATIONSHIP_NEUTRAL, lpRivalData->mPlayerName.GetPlayerName());
                        break;
                    case FlybyRivalData::E_MESSAGE_STYLE_GOOD:
                        lPreRaceMsg.AddMessage(GuiEventPreRaceMessages::E_RELATIONSHIP_GOOD, lpRivalData->mPlayerName.GetPlayerName());
                        break;
                    default:
                        if (CgsDev::Message::gxMessageFilterFlags & 1)
                            *CgsDev::Log::gpDebugPrint << "lpRivalData->meMessageStyle: " << lpRivalData->meMessageStyle << "\n";
                        if (CgsDev::Message::gxMessageFilterFlags & 1)
                            *CgsDev::Log::gpDebugPrint << "lpPreRaceAction->mFlybyData.GetNumberOfCarsToShow(): " << liNumberOfCarsToShow << "\n";
                        CGS_FAIL_AT("Invalid message type in BrnGameModule::TranslateGameActionsToGuiEvents", CGS_ARTIST_FILE, 1428);
                        break;
                    }
                    for (liMsg = 0; liMsg < lpRivalData->miNumberOfMessages; liMsg++)
                    {
                        lPreRaceMsg.AddStringToMessage(liRival, liMsg, lpRivalData->maacMessageIDs[liMsg],
                                                       lpRivalData->maiNumberOfParameters[liMsg], lpRivalData->maacMessageParameter[liMsg]);
                    }
                }
                mGuiModule.AddGuiEvent(lPreRaceMsg, lpGuiInput);

                if (IsOnlineFreeBurnLobby(lpPreRaceAction->meGameMode))
                {
                    GuiOverlayWaitFinishRequest lEnterGameOverlayFinished;
                    lEnterGameOverlayFinished.Construct("CNOnlEntGame");
                    mGuiModule.AddGuiEvent(lEnterGameOverlayFinished, lpGuiInput);
                    if (!lpPreRaceAction->mbFinishedOnlineLobbyMode)
                    {
                        GuiEventNetworkShowFreeBurnIntro lShowFreeBurnIntro;
                        lShowFreeBurnIntro.mbShow = true;
                        lShowFreeBurnIntro.mbFinishedOnlineEvent = lpPreRaceAction->mbFinishedOnlineEvent;
                        mGuiModule.AddGuiEvent(lShowFreeBurnIntro, lpGuiInput);
                    }
                }
                break;
            }

            case E_ACTION_STOP_MODE_INTRO:
            {
                const StopModeIntroAction* lpStopModeIntroAction = reinterpret_cast<const StopModeIntroAction*>(lpAction);
                if (!IsOnlineFreeBurnLobby(lpStopModeIntroAction->meGameMode))
                {
                    GuiEventPreraceIntroDone lExitPrerace;
                    mGuiModule.AddGuiEvent(lExitPrerace, lpGuiInput);
                }
                else
                {
                    GuiEventNetworkSplashEvent lShowSplashEvent;
                    GuiEventNetworkShowFreeBurnIntro lShowFreeBurnIntro;
                    lShowSplashEvent.meSplashState = GuiEventNetworkSplashEvent::E_SPLASH_STATE_SHOW;
                    mGuiModule.AddGuiEvent(lShowSplashEvent, lpGuiInput);
                    lShowFreeBurnIntro.mbShow = false;
                    lShowFreeBurnIntro.mbFinishedOnlineEvent = false;
                    mGuiModule.AddGuiEvent(lShowFreeBurnIntro, lpGuiInput);
                    if (lpStopModeIntroAction->mbMovingBetweenLobbyModes)
                    {
                        GuiEventNetworkSplashEvent lStopSplashEvent;
                        lStopSplashEvent.meSplashState = GuiEventNetworkSplashEvent::E_SPLASH_STATE_STOP;
                        mGuiModule.AddGuiEvent(lStopSplashEvent, lpGuiInput);
                    }
                }
                break;
            }

            case E_ACTION_STOP_MODE_SPLASH:
            {
                GuiEventNetworkSplashEvent lStopSplashEvent;
                lStopSplashEvent.meSplashState = GuiEventNetworkSplashEvent::E_SPLASH_STATE_STOP;
                mGuiModule.AddGuiEvent(lStopSplashEvent, lpGuiInput);
                break;
            }

            case E_ACTION_WORLD_REGION_CHANGE:
            {
                const WorldRegionChangeAction* lpWorldRegionChangeAction = reinterpret_cast<const WorldRegionChangeAction*>(lpAction);
                GuiEventChangeDistrict lChangeDistrict;
                lChangeDistrict.mbProcessed = false;
                lChangeDistrict.mNewWorldRegion = lpWorldRegionChangeAction->mNewWorldRegion;
                mGuiModule.AddGuiEvent(lChangeDistrict, lpGuiInput);
                break;
            }

            case E_ACTION_SET_UP_ALL_DRIVE_THRUS:
            {
                GuiEventUpdateSatNav::SatNavIconInfo* lpSatNavIcon;
                const SetUpAllDriveThrusAction* lpSetUpAllDriveThrusAction = reinterpret_cast<const SetUpAllDriveThrusAction*>(lpAction);
                u32 luIndex;
                for (luIndex = 0;
                     luIndex < lpSetUpAllDriveThrusAction->maDriveThrus.GetLength() && lUpdateSatNav.miNumIcons < GuiEventUpdateSatNav::KI_MAX_SAT_NAV_ICONS;
                     luIndex++)
                {
                    const SetUpAllDriveThrusAction::DriveThruInfo* lpDriveThruInfo = &lpSetUpAllDriveThrusAction->maDriveThrus[luIndex];
                    lpSatNavIcon = &lUpdateSatNav.maIconInfo[lUpdateSatNav.miNumIcons];
                    switch (lpDriveThruInfo->meType)
                    {
                    case BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD:
                        lpSatNavIcon->SetIconType(GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_JUNKYARD);
                        break;
                    case BrnTrigger::GenericRegion::E_TYPE_GAS_STATION:
                        lpSatNavIcon->SetIconType(GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_GAS_STATION);
                        break;
                    case BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP:
                        lpSatNavIcon->SetIconType(GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_BODYSHOP);
                        break;
                    case BrnTrigger::GenericRegion::E_TYPE_CAR_PARK:
                        lpSatNavIcon->SetIconType(GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_CAR_PARK);
                        break;
                    case BrnTrigger::GenericRegion::E_TYPE_TIRE_SHOP:
                        lpSatNavIcon->SetIconType(GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_TIRE_SHOP);
                        break;
                    case BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP:
                        lpSatNavIcon->SetIconType(GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_PAINT_SHOP);
                        break;
                    default:
                        if (CgsDev::Message::gxMessageFilterFlags & 1)
                            *CgsDev::Log::gpDebugPrint << "Found an unhandled drivethrough of type " << lpDriveThruInfo->meType;
                        lpSatNavIcon->SetIconType(GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_LANDMARK);
                        break;
                    }
                    lpSatNavIcon->mv3Position = Vector3(lpDriveThruInfo->mfXCoord, 0.0f, lpDriveThruInfo->mfZCoord);
                    lpSatNavIcon->mCgsId = lpDriveThruInfo->mDriveThruId;
                    lpSatNavIcon->mu8DesignIndex = 0;
                    lpSatNavIcon->mfRotation = 0.0f;
                    lpSatNavIcon->mfSpeedMph = 0.0f;
                    lpSatNavIcon->mbIsHiddenDriveThru = false;
                    lUpdateSatNav.miNumIcons++;
                }
                break;
            }

            case E_ACTION_CLOSE_DRIVE_THRU:
            {
                const CloseDriveThruAction* lpTurnOffDriveThruIcon = reinterpret_cast<const CloseDriveThruAction*>(lpAction);
                GuiEventHideDriveThru lTurnOffDriveThruEvent;
                lTurnOffDriveThruEvent.mDriveThruID = lpTurnOffDriveThruIcon->mDriveThruId;
                mGuiModule.AddGuiEvent(lTurnOffDriveThruEvent, lpGuiInput);
                break;
            }

            case E_ACTION_SET_LANDMARK_RACES:
            {
                const SetLandmarkRacesAction* lpSlamAction = reinterpret_cast<const SetLandmarkRacesAction*>(lpAction);
                GuiEventSetAvailablePresetRaces lSaprEvent;
                memcpy(lSaprEvent.maPresetRaces, lpSlamAction->maRaces, lpSlamAction->muNumRaces * sizeof(BrnProgression::Race));
                lSaprEvent.miNumPresetRaces = lpSlamAction->muNumRaces;
                mGuiModule.AddGuiEvent(lSaprEvent, lpGuiInput);
                break;
            }

            case E_ACTION_PAYBACK_ACTIVATED:
            {
                const PaybackActivatedAction* lpPaybackReceived = reinterpret_cast<const PaybackActivatedAction*>(lpAction);
                GuiPaybackReceivedEvent lPaybackEvent;
                lPaybackEvent.meTrickType = lpPaybackReceived->mePaybackType;
                mGuiModule.AddGuiEvent(lPaybackEvent, lpGuiInput);
                break;
            }

            case E_ACTION_PAYBACK_OVER:
            {
                GuiPaybackOverEvent lPaybackEvent;
                mGuiModule.AddGuiEvent(lPaybackEvent, lpGuiInput);
                break;
            }

            case E_ACTION_BODY_SHOP_DRIVE_THRU:
            {
                const BodyShopDriveThruAction* lpBsdtAction = reinterpret_cast<const BodyShopDriveThruAction*>(lpAction);
                GuiDriveThroughEvent lDriveThroughEvent;
                lDriveThroughEvent.meDriveThroughType = GuiDriveThroughEvent::E_DRIVE_THROUGH_TYPE_BODY_SHOP;
                lDriveThroughEvent.mbEffective = lpBsdtAction->mbEffective;
                mGuiModule.AddGuiEvent(lDriveThroughEvent, lpGuiInput);
                break;
            }

            case E_ACTION_PAINT_SHOP_DRIVE_THRU:
            {
                GuiDriveThroughEvent lDriveThroughEvent;
                lDriveThroughEvent.meDriveThroughType = GuiDriveThroughEvent::E_DRIVE_THROUGH_TYPE_PAINT_SHOP;
                lDriveThroughEvent.mbEffective = true;
                mGuiModule.AddGuiEvent(lDriveThroughEvent, lpGuiInput);
                break;
            }

            case E_ACTION_GAS_STATION_DRIVE_THRU:
            {
                GuiDriveThroughEvent lDriveThroughEvent;
                lDriveThroughEvent.meDriveThroughType = GuiDriveThroughEvent::E_DRIVE_THROUGH_TYPE_GAS_STATION;
                lDriveThroughEvent.mbEffective = true;
                mGuiModule.AddGuiEvent(lDriveThroughEvent, lpGuiInput);
                break;
            }

            case E_ACTION_DRIVE_THRU_CLOSED:
            {
                GuiDriveThroughEvent lDriveThroughEvent;
                lDriveThroughEvent.meDriveThroughType = GuiDriveThroughEvent::E_DRIVE_THROUGH_TYPE_FAILED;
                lDriveThroughEvent.mbEffective = false;
                mGuiModule.AddGuiEvent(lDriveThroughEvent, lpGuiInput);
                break;
            }

            case E_ACTION_DRIVE_THRU_DISCOVERED:
            {
                GuiEventDriveThruDiscovered lDriveThruDiscoveredEvent;
                const DriveThruDiscoveredAction* lpDriveThruDiscoveredAction = reinterpret_cast<const DriveThruDiscoveredAction*>(lpAction);
                lDriveThruDiscoveredEvent.miNumDiscovered = lpDriveThruDiscoveredAction->miNumDiscoveredDriveThrusOfType;
                lDriveThruDiscoveredEvent.miNumTotal = lpDriveThruDiscoveredAction->miTotalDriveThrusOfType;
                lDriveThruDiscoveredEvent.meDriveThruType = lpDriveThruDiscoveredAction->meDriveThruType;
                mGuiModule.AddGuiEvent(lDriveThruDiscoveredEvent, lpGuiInput);
                break;
            }

            case E_ACTION_ALL_EVENTS_DISCOVERED:
            {
                GuiEventAllJunctionsDiscovered lJunctionsDiscoveredEvent;
                mGuiModule.AddGuiEvent(lJunctionsDiscoveredEvent, lpGuiInput);
                break;
            }

            case E_ACTION_ALL_RIVALS_SHUTDOWN:
            {
                GuiEventAllOfRivalsShutdown lGuiEventAllOfRivalsShutdown;
                mGuiModule.AddGuiEvent(lGuiEventAllOfRivalsShutdown, lpGuiInput);
                break;
            }

            case E_ACTION_ALL_EVENT_TYPE_WON:
            {
                const AllEventTypeWonAction* lpAllEventTypeWonAction = reinterpret_cast<const AllEventTypeWonAction*>(lpAction);
                CGS_ASSERT_AT(lpAllEventTypeWonAction != 0, "lpAllEventTypeWonAction != NULL", CGS_ARTIST_FILE, 1707);
                GuiEventAllOfTypeComplete lGuiEventAllOfTypeComplete;
                lGuiEventAllOfTypeComplete.leGameEventType = lpAllEventTypeWonAction->leGameEventType;
                mGuiModule.AddGuiEvent(lGuiEventAllOfTypeComplete, lpGuiInput);
                break;
            }

            case E_ACTION_ALL_EVENTS_OF_TYPE_DISCOVERED:
            {
                const AllEventsDiscoveredOfTypeAction* lpAllEventsDiscoveredOfTypeAction = reinterpret_cast<const AllEventsDiscoveredOfTypeAction*>(lpAction);
                CGS_ASSERT_AT(lpAllEventsDiscoveredOfTypeAction != 0, "lpAllEventsDiscoveredOfTypeAction != NULL", CGS_ARTIST_FILE, 1719);
                GuiEventAllJunctionsDiscoveredOfType lGuiEventAllJunctionsDiscoveredOfType;
                lGuiEventAllJunctionsDiscoveredOfType.leGameEventType = lpAllEventsDiscoveredOfTypeAction->leGameEventType;
                mGuiModule.AddGuiEvent(lGuiEventAllJunctionsDiscoveredOfType, lpGuiInput);
                break;
            }

            case E_ACTION_ALL_DRIVE_THRUS_DISCOVERED:
            {
                GuiEventAllDriveThrusDiscovered lDriveThrusDiscoveredEvent;
                mGuiModule.AddGuiEvent(lDriveThrusDiscoveredEvent, lpGuiInput);
                break;
            }

            case E_ACTION_MODE_TIME_REMAINING:
            {
                const ModeTimeOutTimerEvent* lpTimeOutTimer = reinterpret_cast<const ModeTimeOutTimerEvent*>(lpAction);
                CGS_ASSERT_AT(lpTimeOutTimer != 0, "lpTimeOutTimer != NULL", CGS_ARTIST_FILE, 1740);
                GuiEventOnlineTimeout lTimeoutEvent;
                lTimeoutEvent.mfTimeLeft = lpTimeOutTimer->mTimeRemaining.GetFloatVal();
                mGuiModule.AddGuiEvent(lTimeoutEvent, lpGuiInput);
                break;
            }

            case E_ACTION_SET_TAKEDOWN_CAMERA_STATE:
            {
                const SetTakedownCameraAction* lpTakedownCameraAction = reinterpret_cast<const SetTakedownCameraAction*>(lpAction);
                CGS_ASSERT_AT(lpTakedownCameraAction != 0, "lpTakedownCameraAction != NULL", CGS_ARTIST_FILE, 1751);
                GuiPlayerCrashingStateChangeEvent lCrashingEvent;
                lCrashingEvent.meCurrentState = lpTakedownCameraAction->mbActive ? GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_START_TAKEDOWN
                                                                                 : GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_LEAVE_TAKEDOWN;
                mGuiModule.AddGuiEvent(lCrashingEvent, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_PLAYER_CAN_SKIP_CRASH:
            {
                GuiEventCanSkipCrash lSkipCrashEvent;
                mGuiModule.AddGuiEvent(lSkipCrashEvent, lpGuiInput);
                break;
            }

            case E_ACTION_MODE_TIME_UP:
            {
                const HUDMessageTimeUpAction* lpTimeUpAction = reinterpret_cast<const HUDMessageTimeUpAction*>(lpAction);
                GuiEventTimeUp lTimeUpEvent;
                lTimeUpEvent.mbIsPositive = lpTimeUpAction->mbIsPositive;
                mGuiModule.AddGuiEvent(lTimeUpEvent, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_CANT_PAINT:
            {
                GuiEventCantPaintCar lCantPaintEvent;
                mGuiModule.AddGuiEvent(lCantPaintEvent, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_MUST_FIX:
            {
                GuiEventMustFixCarFirst lMustFixEvent;
                mGuiModule.AddGuiEvent(lMustFixEvent, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_JUMP_FAILED:
            {
                GuiEventSuperJumpFailed lSuperJumpFailedEvent;
                mGuiModule.AddGuiEvent(lSuperJumpFailedEvent, lpGuiInput);
                break;
            }

            case E_ACTION_SHOW_JUMP_NAME:
            {
                GuiEventJumpStarted lJumpEvent;
                const ShowJumpNameAction* lpJumpNameAction = reinterpret_cast<const ShowJumpNameAction*>(lpAction);
                CGS_ASSERT_AT(lpJumpNameAction != 0, "lpJumpNameAction != NULL", CGS_ARTIST_FILE, 1813);
                lJumpEvent.mJumpId = lpJumpNameAction->mJumpID;
                mGuiModule.AddGuiEvent(lJumpEvent, lpGuiInput);
                break;
            }

            case E_ACTION_ON_STUNT_ELEMENT_COMPLETE:
            {
                const OnStuntElementCompleteAction* lpStuntAction = reinterpret_cast<const OnStuntElementCompleteAction*>(lpAction);
                GuiAutosaveRequestEvent lAutosaveEvent;
                switch (lpStuntAction->meCurrentGameMode)
                {
                case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8:
                case 10: case 11: case 12: case 13: case 14: case 16: case 17:
                {
                    GuiEventBoostBarStuntInfo lGuiEventBoostBarStuntInfo;
                    lGuiEventBoostBarStuntInfo.meStuntType = MapStuntEnumsFromGameplayToGui(lpStuntAction->meStuntElementType);
                    lGuiEventBoostBarStuntInfo.miCurrentCount = lpStuntAction->miCurrentCount;
                    lGuiEventBoostBarStuntInfo.miTotalCount = lpStuntAction->miTotalCount;
                    mGuiModule.AddGuiEvent(lGuiEventBoostBarStuntInfo, lpGuiInput);
                    break;
                }
                default:
                {
                    GuiEventStuntInfo lGuiEventStuntInfo;
                    lGuiEventStuntInfo.meStuntType = MapStuntEnumsFromGameplayToGui(lpStuntAction->meStuntElementType);
                    lGuiEventStuntInfo.miCurrentCount = lpStuntAction->miCurrentCount;
                    lGuiEventStuntInfo.miTotalCount = lpStuntAction->miTotalCount;
                    mGuiModule.AddGuiEvent(lGuiEventStuntInfo, lpGuiInput);
                    break;
                }
                }
                mGuiModule.AddGuiEvent(lAutosaveEvent, lpGuiInput);
                break;
            }

            case E_ACTION_REQUEST_AUTOSAVE:
            {
                const RequestAutoSaveAction* lpRequestAutosaveAction = reinterpret_cast<const RequestAutoSaveAction*>(lpAction);
                GuiAutosaveRequestEvent lAutosaveEvent;
                lAutosaveEvent.mbForceAutosave = lpRequestAutosaveAction->mbForceAutosave;
                mGuiModule.AddGuiEvent(lAutosaveEvent, lpGuiInput);
                break;
            }

            case E_ACTION_ON_STUNT_ELEMENT_COMPLETE_FOR_COUNTY:
            {
                const OnStuntElementCompleteForCountyAction* lpSectionComplete = reinterpret_cast<const OnStuntElementCompleteForCountyAction*>(lpAction);
                GuiEventStuntAreaComplete lGuiAreaComplete;
                lGuiAreaComplete.meStuntElementType = MapStuntEnumsFromGameplayToGui(lpSectionComplete->meStuntElementType);
                lGuiAreaComplete.meCounty = lpSectionComplete->meCounty;
                mGuiModule.AddGuiEvent(lGuiAreaComplete, lpGuiInput);
                break;
            }

            case E_ACTION_ON_STUNT_ELEMENT_COMPLETE_BY_TYPE:
            {
                const OnStuntElementCompleteByTypeAction* lpSectionComplete = reinterpret_cast<const OnStuntElementCompleteByTypeAction*>(lpAction);
                GuiEventStuntAllComplete lGuiAllComplete;
                lGuiAllComplete.meStuntElementType = MapStuntEnumsFromGameplayToGui(lpSectionComplete->meStuntElementType);
                mGuiModule.AddGuiEvent(lGuiAllComplete, lpGuiInput);
                break;
            }

            case E_ACTION_GAME_COMPLETION_RESULTS:
            {
                const GameCompletionResultsAction* lpComplete = reinterpret_cast<const GameCompletionResultsAction*>(lpAction);
                if (lpComplete->meGameMode != E_MODE_NONE)
                {
                    GuiEventGameCompletedOnline lGuiEventGameCompletedOnline;
                    lGuiEventGameCompletedOnline.mbOneHundredPercentComplete = lpComplete->mbGameComplete;
                    lGuiEventGameCompletedOnline.mbCompletionSequenceShown = lpComplete->mbCompletionAlreadyRecorded;
                    mGuiModule.AddGuiEvent(lGuiEventGameCompletedOnline, lpGuiInput);
                }
                else
                {
                    GuiEventGameCompleted lCompleteEvent;
                    lCompleteEvent.mbComplete = lpComplete->mbGameComplete;
                    lCompleteEvent.mbCompletionSequenceShown = lpComplete->mbCompletionAlreadyRecorded;
                    mGuiModule.AddGuiEvent(lCompleteEvent, lpGuiInput);
                }
                break;
            }

            case E_ACTION_TRIGGER:
            {
                const TriggerAction* lpTriggerAction = reinterpret_cast<const TriggerAction*>(lpAction);
                CGS_ASSERT_AT(lpTriggerAction != 0, "lpTriggerAction != NULL", CGS_ARTIST_FILE, 1931);
                if (lpTriggerAction->meTriggerType == BrnTrigger::TriggerRegion::E_TYPE_LANDMARK)
                {
                    GuiEventEnterLandmarkArea lEnterLandmark;
                    lEnterLandmark.mLandmarkIndex = BrnGameState::LandmarkIndex(static_cast<s16>(lpTriggerAction->miTriggerIndex));
                    mGuiModule.AddGuiEvent(lEnterLandmark, lpGuiInput);
                }
                break;
            }

            case E_ACTION_ON_TRAFFIC_CHECKING_CHAIN:
            {
                const TrafficCheckingChainAction* lpCheckingAction = reinterpret_cast<const TrafficCheckingChainAction*>(lpAction);
                GuiTrafficCheckEvent lCheckingEvent;
                lCheckingEvent.miCount = lpCheckingAction->miChainSize;
                mGuiModule.AddGuiEvent(lCheckingEvent, lpGuiInput);
                break;
            }

            case E_ACTION_NEAR_MISS:
            {
                const NearMissAction* lpNearMissAction = reinterpret_cast<const NearMissAction*>(lpAction);
                GuiNearMissEvent lNearMissEvent;
                lNearMissEvent.miCount = lpNearMissAction->miCount;
                lNearMissEvent.meNearMissType = static_cast<BrnWorld::ENearMissType>(lpNearMissAction->meNearMissType);
                mGuiModule.AddGuiEvent(lNearMissEvent, lpGuiInput);
                break;
            }

            case E_ACTION_DRIFTING:
            {
                const DriftingAction* lpDriftingAction = reinterpret_cast<const DriftingAction*>(lpAction);
                GuiDriftingEvent lDriftingEvent;
                lDriftingEvent.mfDistance = lpDriftingAction->mfDistance;
                mGuiModule.AddGuiEvent(lDriftingEvent, lpGuiInput);
                break;
            }

            case E_ACTION_SPINNING:
            {
                const SpinningAction* lpSpinningAction = reinterpret_cast<const SpinningAction*>(lpAction);
                GuiSpinningEvent lSpinningEvent;
                lSpinningEvent.mfSpinAngle = lpSpinningAction->mfSpinAngle;
                mGuiModule.AddGuiEvent(lSpinningEvent, lpGuiInput);
                break;
            }

            case E_ACTION_IN_AIR:
            {
                const InAirAction* lpInAirAction = reinterpret_cast<const InAirAction*>(lpAction);
                GuiInAirEvent lInAirEvent;
                CGS_ASSERT_AT(lpInAirAction != 0, "lpInAirAction", CGS_ARTIST_FILE, 1983);
                lInAirEvent.mfCumulativeAirTime = lpInAirAction->mfCumulativeAirTime;
                lInAirEvent.mfCurrentJumpAirTime = lpInAirAction->mfCurrentJumpAirTime;
                mGuiModule.AddGuiEvent(lInAirEvent, lpGuiInput);
                break;
            }

            case E_ACTION_ONCOMING:
            {
                const OncomingAction* lpOncomingAction = reinterpret_cast<const OncomingAction*>(lpAction);
                GuiOncomingEvent lOncomingEvent;
                lOncomingEvent.mfDistance = lpOncomingAction->mfDistance;
                mGuiModule.AddGuiEvent(lOncomingEvent, lpGuiInput);
                break;
            }

            case E_ACTION_TAILGATING:
            {
                const TailgatingAction* lpTailgatingAction = reinterpret_cast<const TailgatingAction*>(lpAction);
                GuiTailgatingEvent lTailgatingEvent;
                lTailgatingEvent.mfDistance = lpTailgatingAction->mfDistance;
                mGuiModule.AddGuiEvent(lTailgatingEvent, lpGuiInput);
                break;
            }

            case E_ACTION_AFTERTOUCH:
            {
                const AftertouchAction* lpAftertouchGameAction = reinterpret_cast<const AftertouchAction*>(lpAction);
                GuiAftertouchEvent lAftertouch;
                lAftertouch.mRaceCarIndex = lpAftertouchGameAction->meRaceCarIndex;
                lAftertouch.mv2Direction = Vector2(lpAftertouchGameAction->mfSidewaysAftertouch, lpAftertouchGameAction->mfForwardAftertouch);
                mGuiModule.AddGuiEvent(lAftertouch, lpGuiInput);
                break;
            }

            case E_ACTION_PROGRESSION_PROFILE_DATA:
            {
                const ProgressionProfileDataAction* lpProgressionProfileDataAction = reinterpret_cast<const ProgressionProfileDataAction*>(lpAction);
                GuiEventProgressionProfileData lProgressionProfileEvent;
                lProgressionProfileEvent.mpProfile = lpProgressionProfileDataAction->mpProgressionProfile;
                lProgressionProfileEvent.mpProgressionData = lpProgressionProfileDataAction->mpProgressionData;
                lProgressionProfileEvent.mbRoadRulesAvailable = lpProgressionProfileDataAction->mbAreRoadRulesAvailable;
                mGuiModule.AddGuiEvent(lProgressionProfileEvent, lpGuiInput);
                break;
            }

            case E_ACTION_WAIT_FOR_STREAMING:
            {
                GuiEventWaitForStreaming lEvent;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case E_ACTION_SET_LOADING_STATE:
            {
                const SetLoadingStateAction* lpLoadingStateAction = reinterpret_cast<const SetLoadingStateAction*>(lpAction);
                if (lpLoadingStateAction->mbStartLoading)
                {
                    GuiEventShowLoadingScreen lLoadingEvent;
                    mGuiModule.AddGuiEvent(lLoadingEvent, lpGuiInput);
                }
                else
                {
                    GuiEventHideLoadingScreen lLoadingEvent;
                    mGuiModule.AddGuiEvent(lLoadingEvent, lpGuiInput);
                }
                break;
            }

            case E_ACTION_PLAYER_INFO_RESPONSE:
            {
                const PlayerInfoResponseAction* lpPlayerInfoResponse = reinterpret_cast<const PlayerInfoResponseAction*>(lpAction);
                GuiPlayerInfoResponse lEvent;
                lEvent.mPlayerInfo = lpPlayerInfoResponse->mPlayerInfo;
                lEvent.mbIsCarDamaged = lpPlayerInfoResponse->mbIsCarDamaged;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case E_ACTION_UNLOCKED_LIVERY_RESPONSE:
            {
                const UnlockedLiveryResponseAction* lpUnlockedLiveryResponse = reinterpret_cast<const UnlockedLiveryResponseAction*>(lpAction);
                GuiCarUnlockedLiveryEvent lEvent;
                s32 liCar;
                s32 liCarCount = lpUnlockedLiveryResponse->maCars.GetLength();
                lEvent.maCars.Construct();
                for (liCar = 0; liCar < liCarCount; liCar++)
                {
                    lEvent.maCars.Append(lpUnlockedLiveryResponse->maCars[liCar]);
                }
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case E_ACTION_CAR_SELECTION_RESPONSE:
            {
                const CarSelectionResponseAction* lpSelectionResponseAction = reinterpret_cast<const CarSelectionResponseAction*>(lpAction);
                GuiCarSelectionEvent lEvent;
                s32 liCar;
                s32 liCarCount = lpSelectionResponseAction->maCars.GetLength();
                lEvent.maCars.Construct();
                for (liCar = 0; liCar < liCarCount; liCar++)
                {
                    lEvent.maCars.Append(lpSelectionResponseAction->maCars[liCar]);
                }
                lEvent.miMaxAvailableCars = lpSelectionResponseAction->miMaxAvailableCars;
                lEvent.mHasBeenDrivenBitArray.Construct();
                lEvent.mHasBeenDrivenBitArray = lpSelectionResponseAction->mHasBeenDrivenBitArray;
                lEvent.mWreckedArray.Construct();
                lEvent.mWreckedArray = lpSelectionResponseAction->mWreckedArray;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case E_ACTION_START_PLAYING_MODE:
            {
                const StartPlayingModeAction* lpStartPlayingModeAction = reinterpret_cast<const StartPlayingModeAction*>(lpAction);
                GuiGameModeStarted lGameModeStartedEvent;
                lGameModeStartedEvent.meGameMode = lpStartPlayingModeAction->meGameMode;
                lGameModeStartedEvent.mDestinationLandmarkID = lpStartPlayingModeAction->mDestinationLandmarkID;
                mGuiModule.AddGuiEvent(lGameModeStartedEvent, lpGuiInput);
                break;
            }

            case E_ACTION_RACE_CAR_REACHED_CHECKPOINT:
            {
                const RaceCarReachedCheckpointAction* lpReachedCheckpointAction = reinterpret_cast<const RaceCarReachedCheckpointAction*>(lpAction);
                GuiRaceCheckpointReached lCheckpointEvent;
                lCheckpointEvent.meActiveRaceCarIndex = lpReachedCheckpointAction->meActiveRaceCarIndex;
                lCheckpointEvent.meGlobalRaceCarIndex = lpReachedCheckpointAction->meGlobalRaceCarIndex;
                lCheckpointEvent.miCheckpointIndex = lpReachedCheckpointAction->miCheckPointIndex;
                mGuiModule.AddGuiEvent(lCheckpointEvent, lpGuiInput);
                break;
            }

            case E_ACTION_BLUE_TEAM_IS_ESCAPING:
            {
                GuiBlueTeamIsEscapingEvent lEvent;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case E_ACTION_BLUE_TEAM_IS_BEHIND_YOU:
            {
                GuiBlueTeamIsBehindYouEvent lEvent;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case E_ACTION_LEADER_REACHED_BOUNDARY:
            {
                const LeaderReachedBoundaryAction* lpBoundaryAction = reinterpret_cast<const LeaderReachedBoundaryAction*>(lpAction);
                if (lpBoundaryAction->mbIsBoundaryInMiles)
                {
                    GuiLeaderPassedMileBoundaryEvent lMileBoundaryEvent;
                    lMileBoundaryEvent.meActiveRaceCarIndex = lpBoundaryAction->meRaceCarIndex;
                    lMileBoundaryEvent.mfDistanceToFinishInMetres = lpBoundaryAction->mfDistanceInMetres;
                    mGuiModule.AddGuiEvent(lMileBoundaryEvent, lpGuiInput);
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                        *CgsDev::Log::gpDebugPrint << "****** LEADER PASSED " << lMileBoundaryEvent.mfDistanceToFinishInMetres * 0.000621371204f << "mi boundary! ********!\n";
                }
                else
                {
                    GuiLeaderPassedKMBoundaryEvent lKMBoundaryEvent;
                    lKMBoundaryEvent.meActiveRaceCarIndex = lpBoundaryAction->meRaceCarIndex;
                    lKMBoundaryEvent.mfDistanceToFinishInMetres = lpBoundaryAction->mfDistanceInMetres;
                    mGuiModule.AddGuiEvent(lKMBoundaryEvent, lpGuiInput);
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                        *CgsDev::Log::gpDebugPrint << "****** LEADER PASSED " << lKMBoundaryEvent.mfDistanceToFinishInMetres * 0.001f << "km boundary! ********!\n";
                }
                break;
            }

            case E_ACTION_PLAYER_ELIMINATED:
            {
                const PlayerEliminatedAction* lpPlayerEliminatedAction = reinterpret_cast<const PlayerEliminatedAction*>(lpAction);
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "****** PLAYER ELIMINATED - TRANSLATING TO GUI EVENT! ********!\n";
                if (lpPlayerEliminatedAction->mbLocalPlayerEliminated)
                {
                    GuiLocalPlayerEliminatedEvent lEvent;
                    mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                }
                else
                {
                    GuiPlayerEliminatedEvent lPlayerEliminatedEvent;
                    lPlayerEliminatedEvent.meActiveRaceCarIndex = lpPlayerEliminatedAction->meActiveRaceCarIndex;
                    mGuiModule.AddGuiEvent(lPlayerEliminatedEvent, lpGuiInput);
                }
                if (lpPlayerEliminatedAction->mbLastBlueTeamMember)
                {
                    GuiLastBlueTeamMemberEvent lLastBlueTeamMemberEvent;
                    mGuiModule.AddGuiEvent(lLastBlueTeamMemberEvent, lpGuiInput);
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                        *CgsDev::Log::gpDebugPrint << "****** LAST BLUE TEAM MEMBER - TRANSLATING TO GUI EVENT! ********!\n";
                }
                break;
            }

            case E_ACTION_TRAITOROUS_TAKEDOWN:
            {
                const TraitorousTakedownAction* lpTraitorousTDAction = reinterpret_cast<const TraitorousTakedownAction*>(lpAction);
                CGS_ASSERT_AT(lpTraitorousTDAction != 0, "lpTraitorousTDAction", CGS_ARTIST_FILE, 2219);
                GuiTraitorousTakedownEvent lTraitorousTDEvent;
                lTraitorousTDEvent.meAggActiveRaceCarIndex = lpTraitorousTDAction->meAggrActiveRaceCarIndex;
                mGuiModule.AddGuiEvent(lTraitorousTDEvent, lpGuiInput);
                break;
            }

            case E_ACTION_PROMPT_DO_INVITE:
            {
                GuiOverlayRequest lPromptDoInviteOverlayRequest;
                lPromptDoInviteOverlayRequest.Construct("GMInvAccept");
                mGuiModule.AddGuiEvent(lPromptDoInviteOverlayRequest, lpGuiInput);
                break;
            }

            case E_ACTION_PROMPT_START_OFFLINE_GAME_MODE:
            {
                GuiOverlayRequest lPromptStartOfflineOverlayRequest;
                lPromptStartOfflineOverlayRequest.Construct("GMStrOffline");
                mGuiModule.AddGuiEvent(lPromptStartOfflineOverlayRequest, lpGuiInput);
                break;
            }

            case E_ACTION_START_PREPARE_FOR_INVITE:
            {
                const StartPrepareForInviteAction* lpInviteAction = reinterpret_cast<const StartPrepareForInviteAction*>(lpAction);
                GuiEventPrepareForInvite lPrepareEvent;
                lPrepareEvent.mbIsLocalUserChangeNeeded = lpInviteAction->mInviteParams.mbIsLocalUserChangeNeeded;
                mGuiModule.AddGuiEvent(lPrepareEvent, lpGuiInput);
                break;
            }

            case E_ACTION_UPDATE_PREPARE_FOR_INVITE:
            {
                GuiEventUpdateForInvite lUpdateEvent;
                mGuiModule.AddGuiEvent(lUpdateEvent, lpGuiInput);
                break;
            }

            case E_ACTION_PERFORM_INVITE:
            {
                GuiEventPerformInvite lEvent;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case E_ACTION_INVITE_COMPLETE:
            {
                GuiEventInviteComplete lInviteComplete;
                const InviteCompleteAction* lpInviteCompleteAction = reinterpret_cast<const InviteCompleteAction*>(lpAction);
                CGS_ASSERT_AT(lpInviteCompleteAction != 0, "lpInviteCompleteAction", CGS_ARTIST_FILE, 2275);
                lInviteComplete.mbSuccess = lpInviteCompleteAction->mbSuccess;
                mGuiModule.AddGuiEvent(lInviteComplete, lpGuiInput);
                break;
            }

            case E_ACTION_LANDMARK_VARIABLE_INFO_RESPONSE:
            {
                CGS_FAIL_AT("Part of offline custom events - no longer exist, and certainly not handled by GUI", CGS_ARTIST_FILE, 2284);
                break;
            }

            case E_ACTION_REGION_FROM_POSITION_RESPONSE:
            {
                const RegionFromPositionResponseAction* lpGameStateResponse = reinterpret_cast<const RegionFromPositionResponseAction*>(lpAction);
                GuiEventReturnDistrict lGuiReturn;
                lGuiReturn.meCounty = lpGameStateResponse->mWorldRegion.GetCounty();
                lGuiReturn.meDistrict = lpGameStateResponse->mWorldRegion.GetDistrict();
                mGuiModule.AddGuiEvent(lGuiReturn, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_LEADING:
            {
                const HUDMessageLeadingAction* lpHUDMessageLeading = reinterpret_cast<const HUDMessageLeadingAction*>(lpAction);
                GuiInEventLeaderSplit lLeaderEvent;
                lLeaderEvent.mLeadersCarID = lpHUDMessageLeading->mLeadingCarID;
                lLeaderEvent.mfLeadTime = lpHUDMessageLeading->mfLeadTime;
                lLeaderEvent.mbLocalPlayerIsLeading = lpHUDMessageLeading->mbLocalPlayerIsLeading;
                lLeaderEvent.meLeaderActiveRaceCarIndex = lpHUDMessageLeading->meLeadingCarIndex;
                mGuiModule.AddGuiEvent(lLeaderEvent, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_NECK_AND_NECK:
            {
                GuiInEventNeckAndNeck lNeckAndNeckEvent;
                mGuiModule.AddGuiEvent(lNeckAndNeckEvent, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_X_FINISHES:
            {
                const HUDMessageXFinishesAction* lpHUDMessageFinishes = reinterpret_cast<const HUDMessageXFinishesAction*>(lpAction);
                GuiInEventFinisher lWinnerEvent;
                lWinnerEvent.meActiveRaceCarIndex = lpHUDMessageFinishes->meRivalRaceCarIndex;
                lWinnerEvent.miFinishPosition = lpHUDMessageFinishes->miFinishPosition;
                mGuiModule.AddGuiEvent(lWinnerEvent, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_X_REACHES_CHECKPOINT:
            {
                const HUDMessageXReachesCheckpointAction* lpHUDMessageRivalAtCheckpoint = reinterpret_cast<const HUDMessageXReachesCheckpointAction*>(lpAction);
                GuiInEventRivalProgress lCheckpointEvent;
                lCheckpointEvent.mLandmarkID = lpHUDMessageRivalAtCheckpoint->mLandmarkID;
                lCheckpointEvent.mRivalID = lpHUDMessageRivalAtCheckpoint->mRivalID;
                lCheckpointEvent.meRivalActiveRaceCarIndex = lpHUDMessageRivalAtCheckpoint->meRivalRaceCarIndex;
                mGuiModule.AddGuiEvent(lCheckpointEvent, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_X_CRASHES:
            {
                const HUDMessageXCrashesAction* lpHUDMessageXCrashes = reinterpret_cast<const HUDMessageXCrashesAction*>(lpAction);
                GuiNetworkPlayerCrashingEvent lCrashEvent;
                lCrashEvent.mRivalCarID = lpHUDMessageXCrashes->mRivalID;
                lCrashEvent.meNetworkPlayerActiveRaceCarIndex = lpHUDMessageXCrashes->meRivalRaceCarIndex;
                mGuiModule.AddGuiEvent(lCrashEvent, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_BHR_CHECKPOINT:
            {
                GuiBHRCheckpointReachedEvent lBHRCheckpointReachedEvent;
                const HUDMessageBHRCheckpointAction* lpHUDMessageBHRCheckpoint = reinterpret_cast<const HUDMessageBHRCheckpointAction*>(lpAction);
                CGS_ASSERT_AT(lpHUDMessageBHRCheckpoint != 0, "lpHUDMessageBHRCheckpoint", CGS_ARTIST_FILE, 2406);
                lBHRCheckpointReachedEvent.meActiveRaceCarIndex = lpHUDMessageBHRCheckpoint->meActiveRaceCarIndex;
                lBHRCheckpointReachedEvent.miNumCheckpointsToGo = lpHUDMessageBHRCheckpoint->miNumCheckpointsToGo;
                mGuiModule.AddGuiEvent(lBHRCheckpointReachedEvent, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_BHR_RUNNER_CRASHED:
            {
                GuiHUDMessageBHRRunnerCrashed lBHRRunnerCrashesEvent;
                const HUDMessageBHRRunnerCrashedAction* lpHUDMessageBHRRunnerCrashesEvent = reinterpret_cast<const HUDMessageBHRRunnerCrashedAction*>(lpAction);
                CGS_ASSERT_AT(lpHUDMessageBHRRunnerCrashesEvent != 0, "lpHUDMessageBHRRunnerCrashesEvent", CGS_ARTIST_FILE, 2422);
                lBHRRunnerCrashesEvent.meActiveRaceCarIndex = lpHUDMessageBHRRunnerCrashesEvent->meActiveRaceCarIndex;
                lBHRRunnerCrashesEvent.miNumCrashesToGo = lpHUDMessageBHRRunnerCrashesEvent->miNumCrashesToGo;
                mGuiModule.AddGuiEvent(lBHRRunnerCrashesEvent, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_STUNT_PERFORMED:
            {
                GuiHUDMessageStuntPerformed lStuntPerformedGuiMessage;
                const BrnGameState::HUDMessageLogic::StuntPerformedMessage* lpStuntPerformed = reinterpret_cast<const BrnGameState::HUDMessageLogic::StuntPerformedMessage*>(lpAction);
                lStuntPerformedGuiMessage.mStuntInfo = lpStuntPerformed->mStuntInfo;
                mGuiModule.AddGuiEvent(lStuntPerformedGuiMessage, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_COMBO_PERFORMED:
            {
                GuiHUDMessageComboPerformed lComboPerformedGuiMessage;
                const BrnGameState::HUDMessageLogic::ComboPerformedMessage* lpComboPerformed = reinterpret_cast<const BrnGameState::HUDMessageLogic::ComboPerformedMessage*>(lpAction);
                lComboPerformedGuiMessage.miScore = lpComboPerformed->miComboScore;
                lComboPerformedGuiMessage.mbBestScore = lpComboPerformed->mbValidCombo;
                mGuiModule.AddGuiEvent(lComboPerformedGuiMessage, lpGuiInput);
                mGameStateModule.GetDeveloperChallengeManager()->OnStuntRunComboPerformed(&lpComboPerformed->mfComboTime);
                break;
            }

            case E_ACTION_HUD_MESSAGE_STUNT_TIME_UP:
            {
                GuiHUDMessageStuntTimeUp lStuntTimeUpGuiMessage;
                mGuiModule.AddGuiEvent(lStuntTimeUpGuiMessage, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_ONLINE_TEAM_CHANGE:
            {
                GuiOnlineTeamChangeEvent lOnlineTeamChangeEvent;
                const HUDMessageOnlineTeamChangeAction* lpHUDMessageOnlineTeamChangeAction = reinterpret_cast<const HUDMessageOnlineTeamChangeAction*>(lpAction);
                CGS_ASSERT_AT(lpHUDMessageOnlineTeamChangeAction != 0, "lpHUDMessageOnlineTeamChangeAction", CGS_ARTIST_FILE, 2475);
                lOnlineTeamChangeEvent.meActiveRaceCarIndex = lpHUDMessageOnlineTeamChangeAction->meActiveRaceCarIndex;
                mGuiModule.AddGuiEvent(lOnlineTeamChangeEvent, lpGuiInput);
                break;
            }

            case E_ACTION_FREEBURN_CHALLENGE:
            {
                const FreeburnChallengeAction* lpChallengeAction = reinterpret_cast<const FreeburnChallengeAction*>(lpAction);
                CGS_ASSERT_AT(lpChallengeAction != 0, "lpChallengeAction", CGS_ARTIST_FILE, 2488);
                if (lpChallengeAction->meEventType == 0)
                {
                    GuiChallengeStartEvent lStartEvent;
                    lStartEvent.mChallengeID = lpChallengeAction->mChallengeID;
                    lStartEvent.mbIsLocalHost = lpChallengeAction->mbIsHost;
                    mGuiModule.AddGuiEvent(lStartEvent, lpGuiInput);
                }
                else if (lpChallengeAction->meEventType == 1)
                {
                    GuiChallengeTriggerResponse lTriggerResponse;
                    lTriggerResponse.mChallengeID = lpChallengeAction->mChallengeID;
                    lTriggerResponse.mbIsLocalHost = lpChallengeAction->mbIsHost;
                    mGuiModule.AddGuiEvent(lTriggerResponse, lpGuiInput);
                }
                else if (lpChallengeAction->meEventType == 5)
                {
                    GuiChallengeEndEvent lEndEvent;
                    GuiEventOnlineTimeout lTimeoutEvent;
                    lTimeoutEvent.mfTimeLeft = -1.0f;
                    mGuiModule.AddGuiEvent(lTimeoutEvent, lpGuiInput);
                    lEndEvent.meChallengeStatus = lpChallengeAction->meChallengeStatus;
                    lEndEvent.mChallengeID = lpChallengeAction->mChallengeID;
                    lEndEvent.miNumChallengesComplete = lpChallengeAction->miNumChallengesComplete;
                    lEndEvent.miTotalNumChallenges = lpChallengeAction->miTotalNumChallenges;
                    lEndEvent.mbAbortingToStartNewChallenge = lpChallengeAction->mbAbortingToStartNewChallenge;
                    mGuiModule.AddGuiEvent(lEndEvent, lpGuiInput);
                    GuiOnlineReshowShortcutsEvent lReshowShortcuts;
                    mGuiModule.AddGuiEvent(lReshowShortcuts, lpGuiInput);
                }
                else if (lpChallengeAction->meEventType == 6)
                {
                    GuiChallengeResultsFinishedEvent lEResultsFinishedEvent;
                    mGuiModule.AddGuiEvent(lEResultsFinishedEvent, lpGuiInput);
                    GuiOnlineReshowShortcutsEvent lReshowShortcuts;
                    mGuiModule.AddGuiEvent(lReshowShortcuts, lpGuiInput);
                }
                break;
            }

            case E_ACTION_FREEBURN_CHALLENGE_END_NOT_ACTIVE:
            {
                GuiChallengeNotActiveEndEvent lEndEvent;
                mGuiModule.AddGuiEvent(lEndEvent, lpGuiInput);
                break;
            }

            case E_ACTION_FREEBURN_CHALLENGE_UPDATE:
            {
                GuiEventOnlineTimeout lTimeoutEvent;
                GuiChallengeUpdateEvent lUpdateEvent;
                s32 liIndex;
                const FreeburnChallengeUpdateAction* lpUpdateAction = reinterpret_cast<const FreeburnChallengeUpdateAction*>(lpAction);
                lUpdateEvent.miCurrentAction = lpUpdateAction->miCurrentActionIndex;
                CGS_ASSERT_AT(lUpdateEvent.miCurrentAction < BrnResource::ChallengeListEntry::KI_MAX_ACTIONS_PER_CHALLENGE,
                              "lUpdateEvent.miCurrentActionIndex < BrnResource::ChallengeListEntry::KI_MAX_ACTIONS_PER_CHALLENGE", CGS_ARTIST_FILE, 2549);
                lUpdateEvent.miNumTargetsUsed = lpUpdateAction->miNumTargetsUsed;
                for (liIndex = 0; liIndex < lpUpdateAction->miNumTargetsUsed; liIndex++)
                {
                    lUpdateEvent.maiOverallTargetRemaining[liIndex] = lpUpdateAction->maiOverallTargetRemaining[liIndex];
                    CgsCore::MemCpy(lUpdateEvent.maafIndividualTargetContributions[liIndex], lpUpdateAction->maafIndividualTargetContributions[liIndex], sizeof(lUpdateEvent.maafIndividualTargetContributions[liIndex]));
                    CgsCore::MemCpy(lUpdateEvent.maaeComplete[liIndex], lpUpdateAction->maaeCompleted[liIndex], sizeof(lUpdateEvent.maaeComplete[liIndex]));
                }
                mGuiModule.AddGuiEvent(lUpdateEvent, lpGuiInput);
                lTimeoutEvent.mfTimeLeft = lpUpdateAction->mfTimeLeftInChallenge;
                mGuiModule.AddGuiEvent(lTimeoutEvent, lpGuiInput);
                break;
            }

            case E_ACTION_FREEBURN_CHALLENGE_SHOW_SELECTOR:
            {
                GuiEventShowFreeburnChallenge lShowChallengeSelectorEvent;
                const FburnChallengeShowSelectorAction* lpShowSelectorAction = reinterpret_cast<const FburnChallengeShowSelectorAction*>(lpAction);
                CGS_ASSERT_AT(lpShowSelectorAction != 0, "lpShowSelectorAction", CGS_ARTIST_FILE, 2579);
                lShowChallengeSelectorEvent.mChallengeID = lpShowSelectorAction->mChallengeID;
                mGuiModule.AddGuiEvent(lShowChallengeSelectorEvent, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_WRONG_WAY:
            {
                GuiEventWrongWay lHudMsgWrongWay;
                mGuiModule.AddGuiEvent(lHudMsgWrongWay, lpGuiInput);
                break;
            }

            case E_ACTION_WRONG_CAR_FOR_CHALLENGE:
            {
                const WrongCarForChallengeAction* lpWrongCarAction = reinterpret_cast<const WrongCarForChallengeAction*>(lpAction);
                GuiEventFailedToStartEvent lEventStartFailed;
                lEventStartFailed.mSpecialCarID = lpWrongCarAction->mSpecialEventCarId;
                mGuiModule.AddGuiEvent(lEventStartFailed, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_ROAD_RAGE_TIME_EXTENSION:
            {
                const HUDMessageRoadRageTimeExtensionAction* lpExtensionAction = reinterpret_cast<const HUDMessageRoadRageTimeExtensionAction*>(lpAction);
                GuiEventRoadRageTimeExtended lTimeExtMsg;
                lTimeExtMsg.muExtensiontime = lpExtensionAction->muExtensionTime;
                mGuiModule.AddGuiEvent(lTimeExtMsg, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_RIVAL_FIRST_HIT:
            {
                const HUDMessageFirstHitOnRivalAction* lpHUDMessageFirstHitOnRival = reinterpret_cast<const HUDMessageFirstHitOnRivalAction*>(lpAction);
                GuiRivalryStatusChange lRivalryUpdate;
                lRivalryUpdate.mCarID = lpHUDMessageFirstHitOnRival->mCarID;
                lRivalryUpdate.mRivalID = lpHUDMessageFirstHitOnRival->mRivalID;
                lRivalryUpdate.meNewStatus = GuiRivalryStatusChange::E_RIVAL_LEVEL_NEW;
                mGuiModule.AddGuiEvent(lRivalryUpdate, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_RIVAL_IS_A_RIVAL:
            {
                const HUDMessageRivalIsARivalAction* lpHUDMessageRivalIsARival = reinterpret_cast<const HUDMessageRivalIsARivalAction*>(lpAction);
                GuiRivalryStatusChange lRivalryUpdate;
                lRivalryUpdate.mCarID = lpHUDMessageRivalIsARival->mCarID;
                lRivalryUpdate.mRivalID = lpHUDMessageRivalIsARival->mRivalID;
                lRivalryUpdate.meNewStatus = GuiRivalryStatusChange::E_RIVAL_LEVEL_RIVAL;
                mGuiModule.AddGuiEvent(lRivalryUpdate, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_RIVAL_IS_A_TARGET:
            {
                const HUDMessageRivalIsATargetAction* lpHUDMessageRivalIsATarget = reinterpret_cast<const HUDMessageRivalIsATargetAction*>(lpAction);
                GuiRivalryStatusChange lRivalryUpdate;
                lRivalryUpdate.mCarID = lpHUDMessageRivalIsATarget->mCarID;
                lRivalryUpdate.mRivalID = lpHUDMessageRivalIsATarget->mRivalID;
                lRivalryUpdate.meNewStatus = GuiRivalryStatusChange::E_RIVAL_LEVEL_TARGET;
                mGuiModule.AddGuiEvent(lRivalryUpdate, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_RIVAL_IS_WRECKED:
            {
                const HUDMessageRivalIsWreckedAction* lpHUDMessageRivalIsWrecked = reinterpret_cast<const HUDMessageRivalIsWreckedAction*>(lpAction);
                GuiRivalryStatusChange lRivalryUpdate;
                lRivalryUpdate.mCarID = lpHUDMessageRivalIsWrecked->mCarID;
                lRivalryUpdate.mRivalID = lpHUDMessageRivalIsWrecked->mRivalID;
                lRivalryUpdate.meNewStatus = GuiRivalryStatusChange::E_RIVAL_LEVEL_WRECKED;
                mGuiModule.AddGuiEvent(lRivalryUpdate, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_RIVAL_IS_FLEEING:
            {
                const HUDMessageRivalIsFleeingAction* lpHUDMessageRivalIsFleeing = reinterpret_cast<const HUDMessageRivalIsFleeingAction*>(lpAction);
                GuiRivalIsFleeing lHudMsgFleeing;
                lHudMsgFleeing.mCarID = lpHUDMessageRivalIsFleeing->mCarID;
                lHudMsgFleeing.mRivalID = lpHUDMessageRivalIsFleeing->mRivalID;
                mGuiModule.AddGuiEvent(lHudMsgFleeing, lpGuiInput);
                break;
            }

            case E_ACTION_CAR_ADDITION_PRESENTATION_START:
            {
                GuiEventCarJoinedEvent lCarJoinedEvent;
                const CarAdditionPresentationStartAction* lpCarJoiningAction = reinterpret_cast<const CarAdditionPresentationStartAction*>(lpAction);
                lCarJoinedEvent.mJoiningRivalID = lpCarJoiningAction->mRivalID;
                lCarJoinedEvent.mbDoCamera = lpCarJoiningAction->mbDoCamera;
                mGuiModule.AddGuiEvent(lCarJoinedEvent, lpGuiInput);
                break;
            }

            case E_ACTION_OFFLINE_REMOVE_CAR_FROM_MODE:
            {
                GuiEventCarEliminatedFromEvent lCarEliminatedEvent;
                mGuiModule.AddGuiEvent(lCarEliminatedEvent, lpGuiInput);
                break;
            }

            case E_ACTION_CAR_ADDITION_PRESENTATION_END:
            {
                GuiEventCarJoiningPresentationEnd lCarAddingPresentationEndedEvent;
                mGuiModule.AddGuiEvent(lCarAddingPresentationEndedEvent, lpGuiInput);
                break;
            }

            case E_ACTION_REMOTE_PLAYER_DISCONNECTED:
            {
                GuiNetworkRemotePlayerDisconnectEvent lNetworkRemotePlayerDisconnectEvent;
                const RemotePlayerDisconnectedAction* lpNetworkRemotePlayerDisconnectAction = reinterpret_cast<const RemotePlayerDisconnectedAction*>(lpAction);
                CGS_ASSERT_AT(lpNetworkRemotePlayerDisconnectAction != 0, "lpNetworkRemotePlayerDisconnectAction", CGS_ARTIST_FILE, 2736);
                lNetworkRemotePlayerDisconnectEvent.SetNetworkPlayerID(lpNetworkRemotePlayerDisconnectAction->mPlayerID);
                lNetworkRemotePlayerDisconnectEvent.SetActiveRaceCarIndex(lpNetworkRemotePlayerDisconnectAction->meActiveRaceCarIndex);
                mGuiModule.AddGuiEvent(lNetworkRemotePlayerDisconnectEvent, lpGuiInput);
                break;
            }

            case E_ACTION_ROAD_RULES_ENTER_ROAD:
            {
                const BrnGameState::GameStateModuleIO::RoadRulesEnterRoadAction* lpRRAction = reinterpret_cast<const BrnGameState::GameStateModuleIO::RoadRulesEnterRoadAction*>(lpAction);
                GuiEventRoadRuleEnter lRREnter;
                lRREnter.Construct(lpRRAction);
                mGuiModule.AddGuiEvent(lRREnter, lpGuiInput);
                GuiEventRoadRuleData lRoadData;
                lRoadData.Construct(lpRRAction);
                mGuiModule.AddGuiEvent(lRoadData, lpGuiInput);
                break;
            }

            case E_ACTION_ROAD_RULES_UPDATE_TARGET_ROAD_SCORE:
            {
                GuiEventRoadRuleUpdateTargetScores lRRUpdateTarget;
                const BrnGameState::GameStateModuleIO::RoadRulesUpdateTargetScoreAction* lpRRAction = reinterpret_cast<const BrnGameState::GameStateModuleIO::RoadRulesUpdateTargetScoreAction*>(lpAction);
                CGS_ASSERT_AT(lpRRAction != 0, "lpRRAction", CGS_ARTIST_FILE, 2765);
                lRRUpdateTarget.Construct(lpRRAction);
                mGuiModule.AddGuiEvent(lRRUpdateTarget, lpGuiInput);
                break;
            }

            case E_ACTION_ROAD_RULES_START_RULE:
            {
                const RoadRulesStartRuleAction* lpStartRuleAction = reinterpret_cast<const RoadRulesStartRuleAction*>(lpAction);
                GuiEventRoadRuleBegin lRRBegin;
                lRRBegin.meRuleType = lpStartRuleAction->meScoreType;
                mGuiModule.AddGuiEvent(lRRBegin, lpGuiInput);
                break;
            }

            case E_ACTION_ROAD_RULES_END_RULE:
            {
                const RoadRulesEndRuleAction* lpEndRuleAction = reinterpret_cast<const RoadRulesEndRuleAction*>(lpAction);
                GuiEventRoadRuleEnd lRREnd;
                lRREnd.mRoadId = lpEndRuleAction->mRoadId;
                lRREnd.mfScore = lpEndRuleAction->mfScore;
                lRREnd.meRuleType = lpEndRuleAction->meScoreType;
                lRREnd.mbScoreAttempt = lpEndRuleAction->mbValidAttempt;
                mGuiModule.AddGuiEvent(lRREnd, lpGuiInput);
                break;
            }

            case E_ACTION_ROAD_RULES_LEAVE_ROAD:
            {
                const RoadRulesLeaveRoadAction* lpRoadRulesLeave = reinterpret_cast<const RoadRulesLeaveRoadAction*>(lpAction);
                GuiEventRoadRuleLeave lRRLeave;
                lRRLeave.mRoadId = lpRoadRulesLeave->mRoadId;
                mGuiModule.AddGuiEvent(lRRLeave, lpGuiInput);
                break;
            }

            case E_ACTION_UPCOMING_ROAD_CHANGE:
            {
                const BrnGameState::GameStateModuleIO::UpcomingRoadChangeAction* lpUpcomingRoads = reinterpret_cast<const BrnGameState::GameStateModuleIO::UpcomingRoadChangeAction*>(lpAction);
                GuiEventRoadRuleUpcomingRoads lRRUpcomingRoads;
                lRRUpcomingRoads.Construct(lpUpcomingRoads);
                mGuiModule.AddGuiEvent(lRRUpcomingRoads, lpGuiInput);
                break;
            }

            case E_ACTION_ROAD_RULES_UPDATE:
            {
                const RoadRulesUpdateAction* lpRoadRulesUpdate = reinterpret_cast<const RoadRulesUpdateAction*>(lpAction);
                GuiEventRoadRuleUpdate lRRUpdate;
                if (GuiEventRoadRuleUpdate::msbWorstCaseHudActive)
                {
                    lRRUpdate.mfCurrentTimeElapsed = GuiEventRoadRuleUpdate::msfWorstCaseTimeElapsed;
                }
                else if (lpRoadRulesUpdate->IsScoreActive(BrnStreetData::E_SCORE_TYPE_TIME))
                {
                    lRRUpdate.mfCurrentTimeElapsed = lpRoadRulesUpdate->GetScore(BrnStreetData::E_SCORE_TYPE_TIME);
                }
                if (lpRoadRulesUpdate->IsScoreActive(BrnStreetData::E_SCORE_TYPE_CRASH))
                {
                    lRRUpdate.mfCurrentCrash = static_cast<f32>(mGameStateModule.GetModeManager()->GetScoringSystem()->GetCrashScorer()->GetRawScore());
                    lRRUpdate.miCrashMultiplier = mGameStateModule.GetModeManager()->GetScoringSystem()->GetCrashScorer()->GetScoreMultiplier();
                }
                mGuiModule.AddGuiEvent(lRRUpdate, lpGuiInput);
                break;
            }

            case E_ACTION_ROAD_RULES_NEW_HIGH_SCORE:
            {
                GuiEventRoadRuleNewHighScore lRoadRulesNewHighScoreEvent;
                const RoadRulesNewHighScoreAction* lpRoadRulesHighScoreAction = reinterpret_cast<const RoadRulesNewHighScoreAction*>(lpAction);
                CGS_ASSERT_AT(lpRoadRulesHighScoreAction != 0, "lpRoadRulesHighScoreAction", CGS_ARTIST_FILE, 2858);
                lRoadRulesNewHighScoreEvent.mPlayerName = lpRoadRulesHighScoreAction->mPlayerName;
                lRoadRulesNewHighScoreEvent.mRoadId = lpRoadRulesHighScoreAction->mRoadId;
                lRoadRulesNewHighScoreEvent.mbIsLocalPlayer = lpRoadRulesHighScoreAction->mbIsLocalPlayer;
                lRoadRulesNewHighScoreEvent.meScoreType = lpRoadRulesHighScoreAction->meScoreType;
                lRoadRulesNewHighScoreEvent.miNumScoresLost = lpRoadRulesHighScoreAction->miNumScoresLost;
                lRoadRulesNewHighScoreEvent.miNumRoadsNowRuled = lpRoadRulesHighScoreAction->miNumRoadsNowRuled;
                lRoadRulesNewHighScoreEvent.mbIsWholeRoadOwned = lpRoadRulesHighScoreAction->mbIsWholeRoadOwned;
                lRoadRulesNewHighScoreEvent.mbWasRulePlayersBefore = lpRoadRulesHighScoreAction->mbWasRulePlayersBefore;
                lRoadRulesNewHighScoreEvent.mbMultipleScores = lpRoadRulesHighScoreAction->mbMultipleScores;
                lRoadRulesNewHighScoreEvent.mbOnlineLossButOfflineWin = lpRoadRulesHighScoreAction->mbOnlineLossButOfflineWin;
                mGuiModule.AddGuiEvent(lRoadRulesNewHighScoreEvent, lpGuiInput);
                break;
            }

            case E_ACTION_ROAD_RULES_ACTIVE_RULE_CHANGE:
            {
                const RoadRulesActiveRuleChangeAction* lRRChangeAction = reinterpret_cast<const RoadRulesActiveRuleChangeAction*>(lpAction);
                GuiEventRoadRuleChangeMode lRRSwitch;
                lRRSwitch.meScoreType = lRRChangeAction->meActiveRoadRule;
                mGuiModule.AddGuiEvent(lRRSwitch, lpGuiInput);
                break;
            }

            // Actions 288, 240, 241, 266 to 271 and 298 are the X360's own: no PS3 local, names from ARTIST's asserts.
            case TargetEventDataResponse::mseType:
            {
                const TargetEventDataResponse* lpChallengeEventDataAction = reinterpret_cast<const TargetEventDataResponse*>(lpAction);
                CGS_ASSERT_AT(lpChallengeEventDataAction != 0, "lpChallengeEventDataAction", CGS_ARTIST_FILE, 2893);
                GuiEventChallengedEventDataResponse lEvent;
                lEvent.mu64EventID = lpChallengeEventDataAction->mEventId;
                lEvent.miScore = lpChallengeEventDataAction->miScore;
                lEvent.mPlayerName = lpChallengeEventDataAction->mPlayerName;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case E_ACTION_GAME_STATS_RESPONSE:
            {
                const GameStatsResponseAction* lStatsAction = reinterpret_cast<const GameStatsResponseAction*>(lpAction);
                GuiEventStatsResponse lIncomingStatsEvent;
                lIncomingStatsEvent.miDistanceOffline = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_DISTANCE_DRIVEN_OFFLINE);
                lIncomingStatsEvent.miDistanceOnline = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_DISTANCE_DRIVEN_ONLINE);
                lIncomingStatsEvent.miTimePlayed = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_TIME_PLAYED);
                lIncomingStatsEvent.miPowerParkingBest = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_BEST_POWER_PARKING);
                lIncomingStatsEvent.miPowerParkingBest_BetweenOtherPlayers = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_BEST_POWER_PARKING_BETWEEN_OTHER_PLAYERS);
                lIncomingStatsEvent.miCarsCollected = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_CARS_COLLECTED);
                lIncomingStatsEvent.miCarsTotal = mGameStateModule.GetProgressionManager()->GetMaxCarCount();
                lIncomingStatsEvent.miGolds = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_MEDALS_GOLD);
                lIncomingStatsEvent.miSilvers = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_MEDALS_SILVER);
                lIncomingStatsEvent.miBronzes = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_MEDALS_BRONZE);
                lIncomingStatsEvent.miAllMedalsEarned = lIncomingStatsEvent.miGolds + lIncomingStatsEvent.miSilvers + lIncomingStatsEvent.miBronzes;
                lIncomingStatsEvent.miAllMedalsTotal = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_TOTAL_EVENT_MEDALS);
                lIncomingStatsEvent.miEventMedalsEarned = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_NUM_EVENT_MEDALS);
                lIncomingStatsEvent.miEventMedalsTotal = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_TOTAL_EVENT_MEDALS);
                lIncomingStatsEvent.miRoadRuleMedalsEarned = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_NUM_ROAD_RULE_MEDALS);
                lIncomingStatsEvent.miRoadRuleMedalsTotal = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_TOTAL_ROAD_RULE_MEDALS);
                lIncomingStatsEvent.miRoadRules = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_NUM_ROAD_RULE_MEDALS);
                lIncomingStatsEvent.mRoadsRuledTotal = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_TOTAL_ROAD_RULE_MEDALS);
                lIncomingStatsEvent.miDrivers = 0;
                lIncomingStatsEvent.miDriversTot = lIncomingStatsEvent.miCarsTotal / 2;
                lIncomingStatsEvent.miJumps = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_JUMPS);
                lIncomingStatsEvent.miJumpTot = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_JUMPS_MAX);
                lIncomingStatsEvent.miSmashes = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_SMASHES);
                lIncomingStatsEvent.miSmashTot = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_SMASHES_MAX);
                lIncomingStatsEvent.miStunts = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_STUNTS);
                lIncomingStatsEvent.miStuntTot = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_STUNTS_MAX);
                lIncomingStatsEvent.miSignatureTDs = 0;
                lIncomingStatsEvent.miSignatureTDsTot = 0;
                lIncomingStatsEvent.miTotalTakedowns = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_TAKEDOWNS);
                lIncomingStatsEvent.miStandardTakedowns = lStatsAction->mGameStats.GetTakedownTypeCount(0);
                lIncomingStatsEvent.miVerticalTakedowns = lStatsAction->mGameStats.GetTakedownTypeCount(3);
                lIncomingStatsEvent.miTBoneTakedowns = lStatsAction->mGameStats.GetTakedownTypeCount(2);
                lIncomingStatsEvent.miAftertouchTakedowns = 0;
                lIncomingStatsEvent.miCarTakedowns = lStatsAction->mGameStats.GetTakedownTypeCount(10);
                lIncomingStatsEvent.miVanTakedowns = lStatsAction->mGameStats.GetTakedownTypeCount(11);
                lIncomingStatsEvent.miBusTakedowns = lStatsAction->mGameStats.GetTakedownTypeCount(12);
                lIncomingStatsEvent.miBigRigTakedowns = 0;
                lIncomingStatsEvent.mFaveCarId = lStatsAction->mGameStats.GetValue(GameStats::E_ID_VALUE_TYPE_FAVOURITE_CAR);
                lIncomingStatsEvent.mForgottenCarId = lStatsAction->mGameStats.GetValue(GameStats::E_ID_VALUE_TYPE_FORGOTTEN_CAR);
                lIncomingStatsEvent.mGreatestRivalId = lStatsAction->mGameStats.GetValue(GameStats::E_ID_VALUE_TYPE_NEMESIS);
                lIncomingStatsEvent.mRoadsRuledTime = lStatsAction->mGameStats.GetRoadsRuledCount(0);
                lIncomingStatsEvent.mRoadsRuledCrash = lStatsAction->mGameStats.GetRoadsRuledCount(1);
                lIncomingStatsEvent.mRoadsRuledComplete = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_TOTALROADSRULED);
                lIncomingStatsEvent.mNumberOfRoads = lStatsAction->mGameStats.GetTotalRoads();
                lIncomingStatsEvent.miWinsToNextRank = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_TOTAL_WINS_FOR_NEXT_RANK);
                lIncomingStatsEvent.miCarsToShutdown = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_TOTAL_CARS_TO_SHUTDOWN);
                lIncomingStatsEvent.miDriveThrusFound = mGameStateModule.GetProgressionManager()->GetProfile()->GetDriveThrusFound();
                lIncomingStatsEvent.miRacesWon = mGameStateModule.GetProgressionManager()->GetProfile()->GetGameModeTypeCompletedSinceTheStart(E_MODE_OFFLINE_RACE);
                lIncomingStatsEvent.miRoadRagesWon = mGameStateModule.GetProgressionManager()->GetProfile()->GetGameModeTypeCompletedSinceTheStart(E_MODE_ROAD_RAGE);
                lIncomingStatsEvent.miMarkedManWon = mGameStateModule.GetProgressionManager()->GetProfile()->GetGameModeTypeCompletedSinceTheStart(E_MODE_MARKED_MAN);
                lIncomingStatsEvent.miChallengesWon = mGameStateModule.GetProgressionManager()->GetProfile()->GetGameModeTypeCompletedSinceTheStart(E_MODE_BURNING_ROUTE);
                lIncomingStatsEvent.miStuntRunsWon = mGameStateModule.GetProgressionManager()->GetProfile()->GetGameModeTypeCompletedSinceTheStart(E_MODE_STUNT_ATTACK);
                lIncomingStatsEvent.miBestShowtime = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_BEST_SHOWTIME);
                lIncomingStatsEvent.miBestBoostChain = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_BEST_BOOST_CHAIN);
                lIncomingStatsEvent.miBestDrift = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_BEST_DRIFT);
                lIncomingStatsEvent.miBestOncoming = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_BEST_ONCOMING);
                lIncomingStatsEvent.mfBestAirtime = lStatsAction->mGameStats.GetValue(GameStats::E_FLOAT_VALUE_TYPE_BEST_AIRTIME);
                lIncomingStatsEvent.mfBestSpin = lStatsAction->mGameStats.GetValue(GameStats::E_FLOAT_VALUE_TYPE_BEST_SPIN);
                lIncomingStatsEvent.miBestNumBarrelRolls = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_BEST_NO_BARREL_ROLLS);
                lIncomingStatsEvent.miHighestStuntScore = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_HIGHEST_STUNT_SCORE);
                lIncomingStatsEvent.miBestRoadRageTakedownCount = mGameStateModule.GetProgressionManager()->GetProfile()->GetHighestNumberOfTakeDownsInRoadRage();
                lIncomingStatsEvent.miBodyShopsFound = mGameStateModule.GetProgressionManager()->GetProfile()->GetNumDriveThrusDiscovered(BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP);
                lIncomingStatsEvent.miGasStationsFound = mGameStateModule.GetProgressionManager()->GetProfile()->GetNumDriveThrusDiscovered(BrnTrigger::GenericRegion::E_TYPE_GAS_STATION);
                lIncomingStatsEvent.miPaintShopsFound = mGameStateModule.GetProgressionManager()->GetProfile()->GetNumDriveThrusDiscovered(BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP);
                lIncomingStatsEvent.miJunkYardsFound = mGameStateModule.GetProgressionManager()->GetProfile()->GetNumDriveThrusDiscovered(BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD);
                lIncomingStatsEvent.miBodyShopsTotal = 11;
                lIncomingStatsEvent.miGasStationsTotal = 14;
                lIncomingStatsEvent.miPaintShopsTotal = 5;
                lIncomingStatsEvent.miJunkYardsTotal = 5;
                lIncomingStatsEvent.miTotalDriveThrus = 35;
                lIncomingStatsEvent.miTotalDriveThrusFound = mGameStateModule.GetProgressionManager()->GetProfile()->GetDriveThrusFound();
                lIncomingStatsEvent.miPercentageComplete = static_cast<s32>(lStatsAction->mGameStats.GetValue(GameStats::E_FLOAT_VALUE_PERCENTAGE_COMPLETE));
                lIncomingStatsEvent.miEventsFound = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_EVENTS_FOUND);
                lIncomingStatsEvent.miTotalEvents = lStatsAction->mGameStats.GetValue(GameStats::E_INT_VALUE_TYPE_EVENTS_TOTAL);
                s32 lCountyIndex;
                for (lCountyIndex = 0; lCountyIndex < BrnWorld::E_COUNTY_VALID_COUNT; lCountyIndex++)
                {
                    BrnWorld::ECounty leCountyIndex = static_cast<BrnWorld::ECounty>(lCountyIndex);
                    lIncomingStatsEvent.mBillboardStunts[lCountyIndex] = lStatsAction->mGameStats.GetCurrentStuntElementPerCounty(BrnGameState::E_STUNT_ELEMENT_TYPE_BILLBOARD, leCountyIndex);
                    lIncomingStatsEvent.mJumpStunts[lCountyIndex] = lStatsAction->mGameStats.GetCurrentStuntElementPerCounty(BrnGameState::E_STUNT_ELEMENT_TYPE_JUMP, leCountyIndex);
                    lIncomingStatsEvent.mSmashStunts[lCountyIndex] = lStatsAction->mGameStats.GetCurrentStuntElementPerCounty(BrnGameState::E_STUNT_ELEMENT_TYPE_SMASH, leCountyIndex);
                    lIncomingStatsEvent.mMaxBillboardStunts[lCountyIndex] = lStatsAction->mGameStats.GetMaxStuntElementPerCounty(BrnGameState::E_STUNT_ELEMENT_TYPE_BILLBOARD, leCountyIndex);
                    lIncomingStatsEvent.mMaxJumpStunts[lCountyIndex] = lStatsAction->mGameStats.GetMaxStuntElementPerCounty(BrnGameState::E_STUNT_ELEMENT_TYPE_JUMP, leCountyIndex);
                    lIncomingStatsEvent.mMaxSmashStunts[lCountyIndex] = lStatsAction->mGameStats.GetMaxStuntElementPerCounty(BrnGameState::E_STUNT_ELEMENT_TYPE_SMASH, leCountyIndex);
                }
                mGuiModule.AddGuiEvent(lIncomingStatsEvent, lpGuiInput);
                break;
            }

            case E_ACTION_RANK_INFO_RESPONSE:
            {
                const RankInfoResponseAction* lpRankInfoAction = reinterpret_cast<const RankInfoResponseAction*>(lpAction);
                GuiEventRankProgressResponse lIncomingRankEvent;
                lIncomingRankEvent.Construct(lpRankInfoAction);
                mGuiModule.AddGuiEvent(lIncomingRankEvent, lpGuiInput);
                break;
            }

            case E_ACTION_ALL_RIVALRY_DATA_RESPONSE:
            {
                const RivalryOverviewAction* lpRivalOverview = reinterpret_cast<const RivalryOverviewAction*>(lpAction);
                CGS_ASSERT_AT(GuiEventRivalryFullInfoResponse::KI_MAX_NUM_RIVALS_IN_EVENT >= lpRivalOverview->miRivalsReturned,
                              "BrnGui::GuiEventRivalryFullInfoResponse::KI_MAX_NUM_RIVALS_IN_EVENT >= lpRivalOverview->miRivalsReturned", CGS_ARTIST_FILE, 3047);
                GuiEventRivalryFullInfoResponse lRivalsResponse;
                lRivalsResponse.miRivalsReturned = lpRivalOverview->miRivalsReturned;
                s32 liCurrentRival;
                for (liCurrentRival = 0; liCurrentRival < lpRivalOverview->miRivalsReturned; liCurrentRival++)
                {
                    lRivalsResponse.maRivalIds[liCurrentRival] = lpRivalOverview->mRivalIDs[liCurrentRival];
                    lRivalsResponse.maRivalCarIds[liCurrentRival] = lpRivalOverview->mRivalCarIDs[liCurrentRival];
                    switch (lpRivalOverview->mRivalryStatus[liCurrentRival])
                    {
                    case RivalryOverviewAction::E_RIVALRY_STAGE_INVALID:
                        lRivalsResponse.maRivalryStatus[liCurrentRival] = 0;
                        break;
                    case RivalryOverviewAction::E_RIVALRY_STAGE_UNKNOWN:
                        lRivalsResponse.maRivalryStatus[liCurrentRival] = 1;
                        break;
                    case RivalryOverviewAction::E_RIVALRY_STAGE_DRIVER:
                        lRivalsResponse.maRivalryStatus[liCurrentRival] = 2;
                        break;
                    case RivalryOverviewAction::E_RIVALRY_STAGE_RIVAL:
                        lRivalsResponse.maRivalryStatus[liCurrentRival] = 3;
                        break;
                    case RivalryOverviewAction::E_RIVALRY_STAGE_TARGET:
                        lRivalsResponse.maRivalryStatus[liCurrentRival] = 4;
                        break;
                    case RivalryOverviewAction::E_RIVALRY_STAGE_WRECKED:
                        lRivalsResponse.maRivalryStatus[liCurrentRival] = 5;
                        break;
                    default:
                        CGS_FAIL_STREAM_AT("Unknown rivalry type " << lpRivalOverview->mRivalryStatus[liCurrentRival] << "\n", CGS_ARTIST_FILE, 3099);
                        break;
                    }
                }
                mGuiModule.AddGuiEvent(lRivalsResponse, lpGuiInput);
                break;
            }

            case E_ACTION_ONE_RIVALRY_DATA_RESPONSE:
            {
                const RivalryOneInDepthAction* lpRivalInfo = reinterpret_cast<const RivalryOneInDepthAction*>(lpAction);
                GuiEventRivalInfoResponse lRivalResponse;
                lRivalResponse.mRivalId = lpRivalInfo->mId;
                lRivalResponse.mCarId = lpRivalInfo->mCarId;
                lRivalResponse.meCountyIndex = lpRivalInfo->meCountyIndex;
                lRivalResponse.miRaceWins = lpRivalInfo->miRaceWins;
                CGS_ASSERT_STREAM_AT(lpRivalInfo->miProgressStatus >= 0 && lpRivalInfo->miProgressStatus <= 100, "Invalid progress" << lpRivalInfo->miProgressStatus << "\n", CGS_ARTIST_FILE, 3120);
                lRivalResponse.miProgressStatus = lpRivalInfo->miProgressStatus;
                mGuiModule.AddGuiEvent(lRivalResponse, lpGuiInput);
                break;
            }

            case E_ACTION_SHOW_SATNAV:
            {
                const ShowSatNavAction* lpShowSatNav = reinterpret_cast<const ShowSatNavAction*>(lpAction);
                GuiEventMiniMapSwitch lMiniMapSwitch;
                lMiniMapSwitch.mbVisible = lpShowSatNav->mbShow;
                mGuiModule.AddGuiEvent(lMiniMapSwitch, lpGuiInput);
                break;
            }

            case E_ACTION_PAYBACK_MUGSHOT:
            {
                const PaybackMugshotAction* lpPaybackMugshotAction = reinterpret_cast<const PaybackMugshotAction*>(lpAction);
                GuiMugshotControlEvent lMugshotEvent;
                if (lpPaybackMugshotAction->meMugshotResponse != E_MUGSHOT_RESPONSE_PREPARE_CAPTURE)
                {
                    lMugshotEvent.meResponse = lpPaybackMugshotAction->meMugshotResponse;
                    lMugshotEvent.meImageType = lpPaybackMugshotAction->meImageType;
                    lMugshotEvent.mRoadId = lpPaybackMugshotAction->mRoadRuleBeatenRoadID;
                    lMugshotEvent.mbLocalAggressor = lpPaybackMugshotAction->mbIsTakedownAggressorLocalPlayer;
                    if (lpPaybackMugshotAction->mbIsTakedownAggressorLocalPlayer)
                    {
                        lMugshotEvent.meOpponentARCI = lpPaybackMugshotAction->meTakedownVictimIndex;
                    }
                    else
                    {
                        lMugshotEvent.meOpponentARCI = lpPaybackMugshotAction->meTakedownAggressorIndex;
                    }
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                        *CgsDev::Log::gpDebugPrint << "MUGSHOT EVENT : BRIDGE GAME STATE TO X (1)\n";
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                        *CgsDev::Log::gpDebugPrint << "IMAGE TYPE : " << lMugshotEvent.meImageType << "\n";
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                        *CgsDev::Log::gpDebugPrint << "LOCAL AGG  : " << lMugshotEvent.mbLocalAggressor << "\n";
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                        *CgsDev::Log::gpDebugPrint << "AGG ARCI   : " << lMugshotEvent.meOpponentARCI << "\n";
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                        *CgsDev::Log::gpDebugPrint << "RESPONSE   : " << lMugshotEvent.meResponse << "\n";
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                        *CgsDev::Log::gpDebugPrint << "ROAD?      : " << lMugshotEvent.mRoadId << "\n";
                    mGuiModule.AddGuiEvent(lMugshotEvent, lpGuiInput);
                }
                break;
            }

            case E_ACTION_ABORT_MUGSHOT_CAPTURE:
            {
                const AbortMugshotCaptureAction* lpAbortCaptureAction = reinterpret_cast<const AbortMugshotCaptureAction*>(lpAction);
                GuiMugshotControlEvent lMugshotEvent;
                CGS_ASSERT_AT(lpAbortCaptureAction != 0, "lpAbortCaptureAction", CGS_ARTIST_FILE, 3180);
                lMugshotEvent.meResponse = E_MUGSHOT_RESPONSE_STOP_MY_MUGSHOT;
                lMugshotEvent.meImageType = lpAbortCaptureAction->meImageType;
                lMugshotEvent.mRoadId = 0;
                lMugshotEvent.mbLocalAggressor = lpAbortCaptureAction->mbIsTakedownAggressorLocalPlayer;
                if (lpAbortCaptureAction->mbIsTakedownAggressorLocalPlayer)
                {
                    lMugshotEvent.meOpponentARCI = lpAbortCaptureAction->meTakedownVictimIndex;
                }
                else
                {
                    lMugshotEvent.meOpponentARCI = lpAbortCaptureAction->meTakedownAggressorIndex;
                }
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "MUGSHOT EVENT : BRIDGE GAME STATE TO X (2)\n";
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "IMAGE TYPE : " << lMugshotEvent.meImageType << "\n";
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "LOCAL AGG  : " << lMugshotEvent.mbLocalAggressor << "\n";
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "AGG ARCI   : " << lMugshotEvent.meOpponentARCI << "\n";
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "RESPONSE   : " << lMugshotEvent.meResponse << "\n";
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                    *CgsDev::Log::gpDebugPrint << "ROAD?      : " << lMugshotEvent.mRoadId << "\n";
                mGuiModule.AddGuiEvent(lMugshotEvent, lpGuiInput);
                break;
            }

            case E_ACTION_PAYBACK_LOST:
            {
                GuiPaybackLostEvent lPaybackLostEvent;
                mGuiModule.AddGuiEvent(lPaybackLostEvent, lpGuiInput);
                break;
            }

            case E_ACTION_PAYBACK_VICTIM_LEFT_GAME:
            {
                GuiDirtyVictimLeftGameEvent lVictimLeftGameEvent;
                mGuiModule.AddGuiEvent(lVictimLeftGameEvent, lpGuiInput);
                break;
            }

            case E_ACTION_ONLINE_PLAYER_ADDED:
            {
                GuiEventNetworkPlayerJoinedLobby lPlayerJoinedLobbyEvent;
                const OnlinePlayerAddedAction* lpPlayerAddedAction = reinterpret_cast<const OnlinePlayerAddedAction*>(lpAction);
                lPlayerJoinedLobbyEvent.mNetworkPlayerID = lpPlayerAddedAction->mAddedPlayerNetworkID;
                mGuiModule.AddGuiEvent(lPlayerJoinedLobbyEvent, lpGuiInput);
                break;
            }

            case E_ACTION_CRASH_COMBO:
            {
                const CrashComboAction* lpCrashComboAction = reinterpret_cast<const CrashComboAction*>(lpAction);
                GuiCrashComboEvent lGuiCrashComboEvent;
                lGuiCrashComboEvent.meEntryType = lpCrashComboAction->meEntryType;
                lGuiCrashComboEvent.mfValue = lpCrashComboAction->mfValue;
                mGuiModule.AddGuiEvent(lGuiCrashComboEvent, lpGuiInput);
                break;
            }

            case E_ACTION_NEW_CAR_UNLOCKED:
            {
                const NewCarUnlockedAction* lpNewCarAction = reinterpret_cast<const NewCarUnlockedAction*>(lpAction);
                GuiCarUnlockNewCarEvent lGuiCarUnlockNewCarEvent;
                lGuiCarUnlockNewCarEvent.mCarModelId = lpNewCarAction->mCarModelId;
                mGuiModule.AddGuiEvent(lGuiCarUnlockNewCarEvent, lpGuiInput);
                break;
            }

            case E_ACTION_CAR_UNLOCK_END:
            {
                GuiCarUnlockEndEvent lCarUnlockEndEvent;
                mGuiModule.AddGuiEvent(lCarUnlockEndEvent, lpGuiInput);
                break;
            }

            case E_ACTION_GUI_UPDATE_PLAYER_CAR_ID:
            {
                const GuiUpdatePlayerCarIDAction* lpGuiUpdatePlayerCarIDAction = reinterpret_cast<const GuiUpdatePlayerCarIDAction*>(lpAction);
                GuiChangeCarEvent lChangeCarEvent;
                lChangeCarEvent.mCarId = lpGuiUpdatePlayerCarIDAction->mPlayerCarID;
                CGS_ASSERT_STREAM_AT(lChangeCarEvent.mCarId != 0, "Trying to select a car will null id", CGS_ARTIST_FILE, 3281);
                mGuiModule.AddGuiEvent(lChangeCarEvent, lpGuiInput);
                break;
            }

            case E_ACTION_GUI_CAR_UNLOCK:
            {
                const CarUnlockAction* lpGuiCarUnlockAction = reinterpret_cast<const CarUnlockAction*>(lpAction);
                GuiCarUnlockEvent lCarUnlockEvent;
                lCarUnlockEvent.mCurrentCarToUnlock = lpGuiCarUnlockAction->mCurrentCarToUnlock;
                CGS_ASSERT_STREAM_AT(lCarUnlockEvent.mCurrentCarToUnlock != 0, "Trying to unlock a car will null id", CGS_ARTIST_FILE, 3294);
                mGuiModule.AddGuiEvent(lCarUnlockEvent, lpGuiInput);
                break;
            }

            case E_ACTION_RESET_PLAYER_CAR:
            {
                const ResetPlayerCarAction* lpResetAction = reinterpret_cast<const ResetPlayerCarAction*>(lpAction);
                GuiChangeCarEvent lChangeCarEvent;
                lChangeCarEvent.mCarId = lpResetAction->GetCarModelId();
                CGS_ASSERT_STREAM_AT(lChangeCarEvent.mCarId != 0, "Trying to select a car will null id", CGS_ARTIST_FILE, 3307);
                mGuiModule.AddGuiEvent(lChangeCarEvent, lpGuiInput);
                break;
            }

            case E_ACTION_IMAGE_GALLERY_RENDER_IMAGE:
            {
                const ImageGalleryRenderImageAction* lpRenderImageAction = reinterpret_cast<const ImageGalleryRenderImageAction*>(lpAction);
                GuiEventNetworkPlayerImage lRenderImageEvent;
                CGS_ASSERT_AT(lpRenderImageAction != 0, "lpRenderImageAction", CGS_ARTIST_FILE, 3332);
                lRenderImageEvent.mpTexture = lpRenderImageAction->mpTexture;
                lRenderImageEvent.miTextureIndex = lpRenderImageAction->miTextureIndex;
                mGuiModule.AddGuiEvent(lRenderImageEvent, lpGuiInput);
                break;
            }

            case E_ACTION_IMAGE_GALLERY_IMAGE_INFO:
            {
                const ImageGalleryImageInfoAction* lpImageInfoAction = reinterpret_cast<const ImageGalleryImageInfoAction*>(lpAction);
                GuiImageGalleryImageInfoEvent lImageInfoEvent;
                CGS_ASSERT_AT(lpImageInfoAction != 0, "lpImageInfoAction", CGS_ARTIST_FILE, 3347);
                lImageInfoEvent.mCaptureDate = lpImageInfoAction->mCaptureDate;
                lImageInfoEvent.mWorldRegion = lpImageInfoAction->mWorldRegion;
                lImageInfoEvent.miNumCaptures = lpImageInfoAction->miNumCaptures;
                lImageInfoEvent.miSlotIndex = lpImageInfoAction->miSlotIndex;
                lImageInfoEvent.mPlayerName = lpImageInfoAction->mPlayerName;
                lImageInfoEvent.mbLocked = lpImageInfoAction->mbLocked;
                lImageInfoEvent.mbHasDeleted = lpImageInfoAction->mbHasDeleted;
                mGuiModule.AddGuiEvent(lImageInfoEvent, lpGuiInput);
                break;
            }

            case E_ACTION_IMAGE_GALLERY_COUNT_ACTION:
            {
                const ImageGalleryCountAction* lpCountAction = reinterpret_cast<const ImageGalleryCountAction*>(lpAction);
                GuiImageGalleryCollectedCountEvent lCountEvent;
                lCountEvent.meImageGalleryImageType = lpCountAction->meImageType;
                lCountEvent.miCollectedCount = lpCountAction->miUsedCount;
                mGuiModule.AddGuiEvent(lCountEvent, lpGuiInput);
                break;
            }

            case E_ACTION_IMAGE_GALLERY_DATA_ACTION:
            {
                const ImageGalleryDataAction* lpDataAction = reinterpret_cast<const ImageGalleryDataAction*>(lpAction);
                GuiImageGalleryCollectedDataEvent lDataEvent;
                lDataEvent.meImageGalleryImageType = lpDataAction->meImageType;
                lDataEvent.mActiveBitArray = lpDataAction->mActiveBitArray;
                mGuiModule.AddGuiEvent(lDataEvent, lpGuiInput);
                break;
            }

            case E_ACTION_ROAD_RULES_ROAD_SCORE:
            {
                GuiEventRoadRuleTickerScoreResponse lTickerScoreResponseEvent;
                const RoadRulesRoadScoreAction* lpScoreAction = reinterpret_cast<const RoadRulesRoadScoreAction*>(lpAction);
                CGS_ASSERT_AT(lpScoreAction != 0, "lpScoreAction", CGS_ARTIST_FILE, 3395);
                lTickerScoreResponseEvent.mPlayerName.Construct(lpScoreAction->mPlayerName.GetPlayerName());
                lTickerScoreResponseEvent.mRoadID = lpScoreAction->mRoadID;
                lTickerScoreResponseEvent.mRoadChallengeIndex = lpScoreAction->mChallengeIndex;
                lTickerScoreResponseEvent.meActiveRoadRule = lpScoreAction->meActiveRoadRule;
                lTickerScoreResponseEvent.miOfflineScore = lpScoreAction->miOfflineScore;
                lTickerScoreResponseEvent.miOnlineScore = lpScoreAction->miOnlineScore;
                lTickerScoreResponseEvent.mbAIRulesRoadOffline = lpScoreAction->mbAIRulesRoadOffline;
                lTickerScoreResponseEvent.mbAIRulesRoadOnline = lpScoreAction->mbAIRulesRoadOnline;
                lTickerScoreResponseEvent.mbLocalPlayerRulesRoad = lpScoreAction->mbLocalPlayerRulesRoad;
                mGuiModule.AddGuiEvent(lTickerScoreResponseEvent, lpGuiInput);
                break;
            }

            case E_ACTION_ROAD_RULES_NEW_RULERS:
            {
                GuiEventRoadRuleNewRulers lNewRulersEvent;
                const RoadRulesNewRulersAction* lpNewRulersAction = reinterpret_cast<const RoadRulesNewRulersAction*>(lpAction);
                CGS_ASSERT_AT(lpNewRulersAction != 0, "lpNewRulersAction", CGS_ARTIST_FILE, 3419);
                lNewRulersEvent.mRoadRulesChangedBitArray.Construct();
                lNewRulersEvent.mRoadRulesChangedBitArray.ORArrays(&lNewRulersEvent.mRoadRulesChangedBitArray, &lpNewRulersAction->mRoadRulesChangedBitArray);
                mGuiModule.AddGuiEvent(lNewRulersEvent, lpGuiInput);
                break;
            }

            case E_ACTION_ROAD_RULES_MODE_SWITCH:
            {
                const RoadRulesModeSwitchAction* lpRoadRuleModeSwitchAction = reinterpret_cast<const RoadRulesModeSwitchAction*>(lpAction);
                GuiEventSetRoadRuleScoreMode lRoadRuleScoreModeEvent;
                CGS_ASSERT_AT(lpRoadRuleModeSwitchAction != 0, "lpRoadRuleModeSwitchAction", CGS_ARTIST_FILE, 3438);
                if (lpRoadRuleModeSwitchAction->mbIsOnline)
                {
                    lRoadRuleScoreModeEvent.meNewRoadRuleScoreMode = GuiEventSetRoadRuleScoreMode::E_ROAD_PANEL_MODE_ONLINE;
                }
                else
                {
                    lRoadRuleScoreModeEvent.meNewRoadRuleScoreMode = GuiEventSetRoadRuleScoreMode::E_ROAD_PANEL_MODE_OFFLINE;
                }
                mGuiModule.AddGuiEvent(lRoadRuleScoreModeEvent, lpGuiInput);
                break;
            }

            case E_ACTION_PLAYER_IN_SHORTCUT:
            {
                GuiPlayerInShortcutEvent lPlayerInShortcut;
                const PlayerInShortcutAction* lpShortcutAction = reinterpret_cast<const PlayerInShortcutAction*>(lpAction);
                lPlayerInShortcut.mbPlayerInShortcut = lpShortcutAction->mbIsEnteringShortcut;
                mGuiModule.AddGuiEvent(lPlayerInShortcut, lpGuiInput);
                break;
            }

            case E_ACTION_SAVE_IMAGE_AND_AUTOSAVE:
            {
                GuiEventSaveImageFileAndAutosave lSaveImageEvent;
                const SaveImageAndAutoSaveAction* lpSaveImageAction = reinterpret_cast<const SaveImageAndAutoSaveAction*>(lpAction);
                CGS_ASSERT_AT(lpSaveImageAction != 0, "lpSaveImageAction", CGS_ARTIST_FILE, 3470);
                lSaveImageEvent.mImageFileInfo = lpSaveImageAction->mImageFileInfo;
                mGuiModule.AddGuiEvent(lSaveImageEvent, lpGuiInput);
                break;
            }

            case E_ACTION_LOAD_IMAGES:
            {
                GuiEventLoadImageFiles lLoadImagesEvent;
                const LoadImageFilesAction* lpLoadImagesAction = reinterpret_cast<const LoadImageFilesAction*>(lpAction);
                CGS_ASSERT_AT(lpLoadImagesAction != 0, "lpLoadImagesAction", CGS_ARTIST_FILE, 3486);
                CgsCore::MemCpy(lLoadImagesEvent.maImageFileInfo, lpLoadImagesAction->maImageFileInfo, sizeof(lLoadImagesEvent.maImageFileInfo));
                mGuiModule.AddGuiEvent(lLoadImagesEvent, lpGuiInput);
                break;
            }

            case E_ACTION_BURNOUT_SKILLZ:
            {
                const BurnoutSkillzAction* lpBurnoutSkillzAction = reinterpret_cast<const BurnoutSkillzAction*>(lpAction);
                CGS_ASSERT_AT(lpBurnoutSkillzAction != 0, "lpBurnoutSkillzAction", CGS_ARTIST_FILE, 3503);
                if ((lpBurnoutSkillzAction->miActionFlags & BurnoutSkillzAction::KI_ACTION_TYPE_UPDATED_VALUE) == BurnoutSkillzAction::KI_ACTION_TYPE_UPDATED_VALUE)
                {
                    GuiNewBurnoutSkillzEvent lBurnoutSkillzEvent;
                    lBurnoutSkillzEvent.mNetworkPlayerID = lpBurnoutSkillzAction->mNetworkPlayerID;
                    lBurnoutSkillzEvent.mbUpdateHUDMessage = (lpBurnoutSkillzAction->miActionFlags & BurnoutSkillzAction::KI_ACTION_TYPE_SHOW_HUD_MESSAGE) == BurnoutSkillzAction::KI_ACTION_TYPE_SHOW_HUD_MESSAGE;
                    lBurnoutSkillzEvent.meActiveRaceCarIndex = lpBurnoutSkillzAction->meActiveRaceCarIndex;
                    lBurnoutSkillzEvent.mSkillzData = lpBurnoutSkillzAction->mBurnoutSkillzData;
                    mGuiModule.AddGuiEvent(lBurnoutSkillzEvent, lpGuiInput);
                }
                break;
            }

            case E_ACTION_ROAD_RULES_SKILLZ:
            {
                GuiNewBurnoutHudMessageEvent lSkillsHudMessageEvent;
                const BurnoutRoadRulesSkillzAction* lpRoadRulesSkillzAction = reinterpret_cast<const BurnoutRoadRulesSkillzAction*>(lpAction);
                CGS_ASSERT_AT(lpRoadRulesSkillzAction != 0, "lpRoadRulesSkillzAction", CGS_ARTIST_FILE, 3526);
                if (BurnoutRoadRulesSkillzAction::E_BURNOUT_SKILLZ_UPDATE_TYPE_X_BEAT_YOUR == lpRoadRulesSkillzAction->meUpdateType)
                {
                    lSkillsHudMessageEvent.meMessageType = GuiNewBurnoutHudMessageEvent::E_BURNOUT_SKILLZ_MESSAGE_TYPE_X_BEAT_YOUR;
                }
                else if (BurnoutRoadRulesSkillzAction::E_BURNOUT_SKILLZ_UPDATE_TYPE_X_GOT == lpRoadRulesSkillzAction->meUpdateType)
                {
                    lSkillsHudMessageEvent.meMessageType = GuiNewBurnoutHudMessageEvent::E_BURNOUT_SKILLZ_MESSAGE_TYPE_X_GOT;
                }
                else
                {
                    lSkillsHudMessageEvent.meMessageType = GuiNewBurnoutHudMessageEvent::E_BURNOUT_SKILLZ_MESSAGE_TYPE_YOU_GOT;
                }
                lSkillsHudMessageEvent.meSkill = lpRoadRulesSkillzAction->meSkill;
                lSkillsHudMessageEvent.mRoadID = lpRoadRulesSkillzAction->mRoadID;
                lSkillsHudMessageEvent.meNewOwner = lpRoadRulesSkillzAction->meNewOwner;
                lSkillsHudMessageEvent.mePreviousOwner = E_ACTIVE_RACE_CAR_INDEX_INVALID;
                mGuiModule.AddGuiEvent(lSkillsHudMessageEvent, lpGuiInput);
                break;
            }

            case E_ACTION_SHOWTIME_INTRO_START:
            {
                const ShowtimeIntroAction* lpShowtimeGo = reinterpret_cast<const ShowtimeIntroAction*>(lpAction);
                GuiShowtimeTriggered lShowtimeTriggered;
                lShowtimeTriggered.mbShowtimeEntered = lpShowtimeGo->mbStart;
                mGuiModule.AddGuiEvent(lShowtimeTriggered, lpGuiInput);
                break;
            }

            case E_ACTION_WORLD_STUNT_PERFORMED:
            case E_ACTION_OVERHEAD_SIGN_HIT:
            case E_ACTION_VEHICLE_LEAPT:
            case E_ACTION_VEHICLE_HIT:
            case E_ACTION_ENTER_NEW_ROAD:
            case E_ACTION_SHOWTIME_UPDATE:
            case E_ACTION_SHOWTIME_MODE_SWITCH:
            case E_ACTION_JUST_BOUNCED:
            {
                if (IsShowtimeGameMode(lScoringOutput.meGameModeType))
                {
                    TranslateShowtimeActionToGuiEvent(liActionId, lpAction, lpGuiInput);
                }
                break;
            }

            case E_ACTION_POWER_PARK_RESULT:
            {
                const PowerParkResultAction* lpPowerParkAction = reinterpret_cast<const PowerParkResultAction*>(lpAction);
                GuiPowerParkResult lGuiPowerParkMessage;
                lGuiPowerParkMessage.meOutcome = lpPowerParkAction->meOutcome;
                lGuiPowerParkMessage.miOverallRating = lpPowerParkAction->miOverallRating;
                mGuiModule.AddGuiEvent(lGuiPowerParkMessage, lpGuiInput);
                mGameStateModule.GetModeManager()->GetScoringSystem()->GetStuntScorer(mGameStateModule.GetModeManager()->IsOnlineGameMode())->DealWithPowerPark(lpPowerParkAction);
                break;
            }

            case E_ACTION_IMAGE_GALLERY_LOAD_COMPLETE:
            {
                GuiImageGalleryLoadCompleteEvent lLoadCompleteEvent;
                mGuiModule.AddGuiEvent(lLoadCompleteEvent, lpGuiInput);
                break;
            }

            case E_ACTION_EVENT_STATE_RESPONSE:
            {
                const EventStateResponseAction* lpEventStateResponseAction = reinterpret_cast<const EventStateResponseAction*>(lpAction);
                CGS_ASSERT_AT(lpEventStateResponseAction != 0, "lpEventStateResponseAction", CGS_ARTIST_FILE, 3610);
                GuiEventEventStateResponse lEventStateResponse;
                lEventStateResponse.maEvents = lpEventStateResponseAction->maEvents;
                mGuiModule.AddGuiEvent(lEventStateResponse, lpGuiInput);
                break;
            }

            case E_ACTION_CAR_SELECT_WAITING_FOR_AUDIO:
            {
                const CarSelectWaitingForAudioAction* lpWaitingForAudioAction = reinterpret_cast<const CarSelectWaitingForAudioAction*>(lpAction);
                if (!lpWaitingForAudioAction->mbWaiting)
                {
                    GuiCarSelectReadyToExitEvent lReadyToExitEvent;
                    mGuiModule.AddGuiEvent(lReadyToExitEvent, lpGuiInput);
                }
                break;
            }

            case E_ACTION_CAR_SELECTION_DROPIN_COMPLETE:
            {
                const CarSelectionDropInCompleteAction* lpCarSelectAction = reinterpret_cast<const CarSelectionDropInCompleteAction*>(lpAction);
                GuiCarSelectionChangedDropIn lDropInEvent;
                lDropInEvent.mCarId = lpCarSelectAction->mCarId;
                mGuiModule.AddGuiEvent(lDropInEvent, lpGuiInput);
                break;
            }

            case E_ACTION_CAR_SELECTION_CHANGED_ONLINE:
            {
                const CarSelectionChangedOnlineAction* lpCarSelectAction = reinterpret_cast<const CarSelectionChangedOnlineAction*>(lpAction);
                GuiCarSelectionChangedOnline lDropInEvent;
                lDropInEvent.mCarId = lpCarSelectAction->mCarId;
                mGuiModule.AddGuiEvent(lDropInEvent, lpGuiInput);
                break;
            }

            case E_ACTION_CAR_SELECT_ABORT:
            {
                const CarSelectAbortAction* lpCarSelectAbortAction = reinterpret_cast<const CarSelectAbortAction*>(lpAction);
                GuiCarSelectAbortEvent lAbortEvent;
                lAbortEvent.mbToOnlineEvent = lpCarSelectAbortAction->mbToOnlineEvent;
                mGuiModule.AddGuiEvent(lAbortEvent, lpGuiInput);
                break;
            }

            case E_ACTION_SHUTDOWN:
            {
                const ShutdownAction* lpShutdownAction = reinterpret_cast<const ShutdownAction*>(lpAction);
                GuiShutdownEvent lShutdownEvent;
                lShutdownEvent.mVictimCarID = lpShutdownAction->mVictimCarID;
                mGuiModule.AddGuiEvent(lShutdownEvent, lpGuiInput);
                break;
            }

            case E_ACTION_SHUTDOWN_FINISHED:
            {
                GuiShutdownFinishedEvent lShutdownFinishedEvent;
                mGuiModule.AddGuiEvent(lShutdownFinishedEvent, lpGuiInput);
                break;
            }

            case E_ACTION_FREEBURN_CHALLENGE_EVERY_PLAYER_COMPLETION_STATUS:
            {
                const FburnChallengeEveryPlayerStatusAction* lpEveryPlayerStatusAction = reinterpret_cast<const FburnChallengeEveryPlayerStatusAction*>(lpAction);
                GuiEventFburnChallengeEveryPlayerStatus lEveryPlayerStatusAction;
                lEveryPlayerStatusAction.mStatus = lpEveryPlayerStatusAction->mStatus;
                mGuiModule.AddGuiEvent(lEveryPlayerStatusAction, lpGuiInput);
                break;
            }

            case E_ACTION_SHOW_POPUP:
            {
                GuiOverlayRequest lOverlayRequestEvent;
                const ShowPopupAction* lpPopupRequestAction = reinterpret_cast<const ShowPopupAction*>(lpAction);
                CGS_ASSERT_AT(lpPopupRequestAction != 0, "lpPopupRequestAction", CGS_ARTIST_FILE, 3707);
                lOverlayRequestEvent.Construct(lpPopupRequestAction->mPopupId);
                mGuiModule.AddGuiEvent(lOverlayRequestEvent, lpGuiInput);
                break;
            }

            case E_ACTION_ROAD_RULES_BATCH_QUERY:
            {
                GuiEventRoadRuleBatchDataResponse lRoadRuleBatchQueryResponse;
                const RoadRulesBatchQueryAction* lpRoadRulesBatchQuery = reinterpret_cast<const RoadRulesBatchQueryAction*>(lpAction);
                s32 liIndex;
                CGS_ASSERT_AT(lpRoadRulesBatchQuery != 0, "lpRoadRulesBatchQuery", CGS_ARTIST_FILE, 3734);
                CGS_ASSERT_AT(lpRoadRulesBatchQuery->miNumRoads <= BrnGameState::KI_MAX_CHALLENGES, "lpRoadRulesBatchQuery->miNumRoads <= BrnGameState::KI_MAX_CHALLENGES", CGS_ARTIST_FILE, 3735);
                lRoadRuleBatchQueryResponse.miRoadCount = lpRoadRulesBatchQuery->miNumRoads;
                for (liIndex = 0; liIndex < lpRoadRulesBatchQuery->miNumRoads; liIndex++)
                {
                    lRoadRuleBatchQueryResponse.maRoadIds[liIndex] = lpRoadRulesBatchQuery->maRoadIds[liIndex];
                    lRoadRuleBatchQueryResponse.mabPlayerBeatenOfflineTime[liIndex] = lpRoadRulesBatchQuery->mabPlayerBeatenParTime[liIndex];
                    lRoadRuleBatchQueryResponse.mabPlayerBeatenOfflineCrash[liIndex] = lpRoadRulesBatchQuery->mabPlayerBeatenParCrash[liIndex];
                    lRoadRuleBatchQueryResponse.mabPlayerBeatenOnlineTime[liIndex] = lpRoadRulesBatchQuery->mabPlayerBestOnlineTime[liIndex];
                    lRoadRuleBatchQueryResponse.mabPlayerBeatenOnlineCrash[liIndex] = lpRoadRulesBatchQuery->mabPlayerBestOnlineCrash[liIndex];
                }
                mGuiModule.AddGuiEvent(lRoadRuleBatchQueryResponse, lpGuiInput);
                break;
            }

            case E_ACTION_HUD_MESSAGE_TOOK_LEAD:
            {
                GuiTookLeadEvent lGuiTookLeadEvent;
                const HUDMessageTookLeadAction* lpTookLeadAction = reinterpret_cast<const HUDMessageTookLeadAction*>(lpAction);
                CGS_ASSERT_AT(lpTookLeadAction != 0, "lpTookLeadAction", CGS_ARTIST_FILE, 3759);
                lGuiTookLeadEvent.meLeadActiveRaceCarIndex = lpTookLeadAction->meActiveRaceCarIndex;
                lGuiTookLeadEvent.mOfflineRivalCarID = lpTookLeadAction->mCarId;
                mGuiModule.AddGuiEvent(lGuiTookLeadEvent, lpGuiInput);
                break;
            }

            case TargetEventScoreChangedResponse::mseType:
            {
                GuiEventScoreboardResponseEvScoreTarget lEvent;
                const TargetEventScoreChangedResponse* lpTargetScoreAction = reinterpret_cast<const TargetEventScoreChangedResponse*>(lpAction);
                CGS_ASSERT_AT(lpTargetScoreAction != 0, "lpTargetScoreAction", CGS_ARTIST_FILE, 3775);
                lEvent.mPlayerName = lpTargetScoreAction->mPlayerName;
                lEvent.mbRemoved = lpTargetScoreAction->mbRemoved;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case DldScoreboardResponse::mseType:
            {
                GuiEventScoreboardDownloadedChallengeable lEvent;
                const DldScoreboardResponse* lpDldChallengeableAction = reinterpret_cast<const DldScoreboardResponse*>(lpAction);
                CGS_ASSERT_AT(lpDldChallengeableAction != 0, "lpDldChallengeableAction", CGS_ARTIST_FILE, 3793);
                lEvent.mPlayerName = lpDldChallengeableAction->mPlayerName;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case BrnGameState::HUDMessageLogic::E_HUD_MESSAGE_STUNT_RUN_VICTORY:
            {
                GuiNetworkStuntRunVictoryEvent lEvent;
                const BrnGameState::HUDMessageLogic::StuntRunVictoryMessage* lpVictoryAction = reinterpret_cast<const BrnGameState::HUDMessageLogic::StuntRunVictoryMessage*>(lpAction);
                CGS_ASSERT_AT(lpVictoryAction != 0, "lpVictoryAction", CGS_ARTIST_FILE, 3810);
                lEvent.mbIsLocalPlayer = lpVictoryAction->miTeam;
                lEvent.mPlayerId = lpVictoryAction->mNetworkPlayerID;
                lEvent.mbIsLastPlayer = lpVictoryAction->mbLocalPlayerIsSubject;
                lEvent.mbIsTeammate = lpVictoryAction->mbLocalPlayerOnTeam;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case BrnGameState::HUDMessageLogic::E_HUD_MESSAGE_STUNT_RUN_ELIMINATION:
            {
                GuiNetworkStuntRunEliminationEvent lEvent;
                const BrnGameState::HUDMessageLogic::StuntRunEliminationMessage* lpEliminationAction = reinterpret_cast<const BrnGameState::HUDMessageLogic::StuntRunEliminationMessage*>(lpAction);
                CGS_ASSERT_AT(lpEliminationAction != 0, "lpEliminationAction", CGS_ARTIST_FILE, 3829);
                lEvent.mbIsLocalPlayer = lpEliminationAction->miTeam;
                lEvent.mPlayerId = lpEliminationAction->mNetworkPlayerID;
                lEvent.mbIsTeammate = lpEliminationAction->mbLocalPlayerOnTeam;
                lEvent.mbIsLastPlayer = lpEliminationAction->mbLocalPlayerIsSubject;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case BrnGameState::HUDMessageLogic::E_HUD_MESSAGE_STUNT_RUN_LEADING:
            {
                GuiNetworkStuntRunLeadingEvent lEvent;
                const BrnGameState::HUDMessageLogic::StuntRunLeadingMessage* lpLeadingAction = reinterpret_cast<const BrnGameState::HUDMessageLogic::StuntRunLeadingMessage*>(lpAction);
                CGS_ASSERT_AT(lpLeadingAction != 0, "lpLeadingAction", CGS_ARTIST_FILE, 3848);
                lEvent.mbIsLocalPlayer = lpLeadingAction->miTeam;
                lEvent.mPlayerId = lpLeadingAction->mNetworkPlayerID;
                lEvent.mbIsTeammate = lpLeadingAction->mbLocalPlayerOnTeam;
                lEvent.mbIsLastPlayer = lpLeadingAction->mbLocalPlayerIsSubject;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case BrnGameState::HUDMessageLogic::E_HUD_MESSAGE_STUNT_RUN_COMBO_END:
            {
                GuiNetworkLastStunRunEvent lEvent;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case BrnGameState::HUDMessageLogic::E_HUD_MESSAGE_STUNT_RUN_SCORE:
            {
                GuiNetworkSuntRunInfoMessageEvent lEvent;
                const BrnGameState::HUDMessageLogic::StuntRunScoreMessage* lpMessageAction = reinterpret_cast<const BrnGameState::HUDMessageLogic::StuntRunScoreMessage*>(lpAction);
                CGS_ASSERT_AT(lpMessageAction != 0, "lpMessageAction", CGS_ARTIST_FILE, 3877);
                lEvent.mPlayerId = lpMessageAction->mNetworkPlayerID;
                lEvent.meMessageType = GuiOnlineStuntRunMessageEvent::E_ONLINE_STUNT_RUN_MESSAGE_SCORE;
                lEvent.miValue = lpMessageAction->miScore;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case BrnGameState::HUDMessageLogic::E_HUD_MESSAGE_STUNT_RUN_TIME:
            {
                GuiNetworkSuntRunInfoMessageEvent lEvent;
                const BrnGameState::HUDMessageLogic::StuntRunTimeMessage* lpMessageAction = reinterpret_cast<const BrnGameState::HUDMessageLogic::StuntRunTimeMessage*>(lpAction);
                CGS_ASSERT_AT(lpMessageAction != 0, "lpMessageAction", CGS_ARTIST_FILE, 3896);
                lEvent.meMessageType = GuiOnlineStuntRunMessageEvent::E_ONLINE_STUNT_RUN_MESSAGE_TIME;
                lEvent.mPlayerId = -1;
                lEvent.miValue = static_cast<s32>(lpMessageAction->mfWarningTimeSeconds);
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            case E_ACTION_DEVELOPER_CHALLENGES_COMPLETED:
            {
                GuiDeveloperChallengesCompleted lEvent;
                const DeveloperChallengesCompletedAction* lpDevCompAction = reinterpret_cast<const DeveloperChallengesCompletedAction*>(lpAction);
                CGS_ASSERT_AT(lpDevCompAction != 0, "lpDevCompAction", CGS_ARTIST_FILE, 3914);
                lEvent.mCompletedDeveloperChallenges = lpDevCompAction->mCompleted;
                mGuiModule.AddGuiEvent(lEvent, lpGuiInput);
                break;
            }

            default:
                break;
            }

            liActionId = lGameActionQueue.GetNextEvent(lpAction, &lpAction, &liActionSize);
        }

        GuiEventRacePositionInfo lGuiEventPositionInfo;
        for (s32 liIndex = 0; E_ACTIVE_RACE_CAR_INDEX_COUNT > liIndex; liIndex++)
        {
            lGuiEventPositionInfo.mabValid[liIndex] = lScoringOutput.mabValid[liIndex];
            lGuiEventPositionInfo.mabFinished[liIndex] = lScoringOutput.maCarScoreData[liIndex].mbHasFinished;
            lGuiEventPositionInfo.maiPositions[liIndex] = static_cast<s8>(lScoringOutput.maCarScoreData[liIndex].muRacePosition);
        }
        mGuiModule.AddGuiEvent(lGuiEventPositionInfo, lpGuiInput);

        if (lUpdateSatNav.miNumIcons > 0)
        {
            mGuiModule.AddGuiEvent(lUpdateSatNav, lpGuiInput);
        }
    }
} // namespace BrnGame


#include "GameSource/Game/GameBridgeGameStateToX.h"        // BrnGame::ConvertTrainingTypeToStringId decl

#include "GameShared/GameClasses/Core/CgsAssert.h"         // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "SharedClasses/Progression/BrnTrainingTypes.h"    // BrnProgression::ETrainingType

namespace BrnGame
{
    // ------------------------------------------------------------------------
    // Two file-scope string-ID lookup tables (ARTIST off_82CDBF40 in .data and
    // dword_82FAE290 in .bss). Both are const char*[] with a 4-byte element stride
    // (asm: slwi rX, rX, 2 ; lwzx).
    //   KAC_SPECIFIC_TRAINING_TEXT : const char*[77]   (@0x82CDBF40)
    //   KAC_GENERAL_TRAINING_TEXT  : const char*[128]  (@0x82FAE290)
    //
    // ⭐ RECOVERED FROM THE IMAGE (2026-08-16, tutorial-ticker leg). The previous banner
    // said the contents were "UNRECOVERABLE from this TU's dossier" and left both arrays
    // `extern`-only -- which made this TU unlinkable and left ConvertTrainingTypeToStringId
    // with no data. They are not unrecoverable: the IDA function-only export set has no
    // .rdata, but the UNPACKED .i64 image bytes are readable, and both tables are plain
    // arrays of big-endian pointers into the string blob.
    //
    // ⚠️ NOT TRUSTED ON THE READER'S WORD -- three independent controls, all passed:
    //   1. Element 0 is "TRAINING_LEAVES_JUNKYARD", the ONE entry the old banner already
    //      attested from the dossier. The recovery reproduces it exactly.
    //   2. MEASURED, not eyeballed: 53 of the 54 non-null entries spell the matching
    //      BrnProgression::ETrainingType enumerator (index 2 == TRAINING_START_ENGINE ==
    //      E_TRAINING_TYPE_START_ENGINE, 5/6/7 == the three DRIVES_*_CAR tips, 41/42/43 ==
    //      INTRO_TO_ONLINE_1..3, 71..76 == the six TRAFFIC_*_LICENSE tips). The single
    //      non-match is index 34, "TRAINING_FOUND_CAR_PARK" against
    //      E_TRAINING_TYPE_FINDS_CAR_PARK -- a tense difference between the authored string
    //      id and the enumerator, not a misalignment (both sit at 34, and every neighbour
    //      matches). That enum was derived independently (DWARF + the RequestTraining /
    //      DoesTrainingPauseGame switch arms), so the two agreeing is a real cross-check,
    //      not a restatement.
    //   3. Every recovered id resolves in the SHIPPED language data: CRC-32(id) is present
    //      exactly once in LANGUAGE/0002.bundle (already loaded at boot), and the string it
    //      points at is the tutorial line -- e.g. TRAINING_START_ENGINE resolves to
    //      "Okay, let's just check this thing still starts. Hold the accelerator (right
    //      trigger) to fire up the engine."
    //
    // The NULL slots are null IN THE IMAGE (types with no ticker string: 4, 9, 16..19, 32,
    // 33, 39, 48, 56, 57, 59..69). ConvertTrainingTypeToStringId returns them verbatim and
    // its caller (TranslateGameActionsToGuiEvents case 148) tests the result for NULL before
    // building the ticker event, so a null is a live, load-bearing value -- not a hole.
    // ARTIST 0x82CDBF40 is the initialized pointer array in .data.
    static const char* KAC_SPECIFIC_TRAINING_TEXT[77] =
    {
        /*  0 */ "TRAINING_LEAVES_JUNKYARD",
        /*  1 */ "TRAINING_MAP_APPEARS",
        /*  2 */ "TRAINING_START_ENGINE",
        /*  3 */ "TRAINING_FIRST_USE_AUTOREPAIR",
        /*  4 */ 0,
        /*  5 */ "TRAINING_DRIVES_STUNT_CAR",
        /*  6 */ "TRAINING_DRIVES_DANGER_CAR",
        /*  7 */ "TRAINING_DRIVES_AGGRESSION_CAR",
        /*  8 */ "TRAINING_DISCOVERS_EVENT",
        /*  9 */ 0,
        /* 10 */ "TRAINING_USES_GAS_STATION",
        /* 11 */ "TRAINING_USES_BODY_SHOP",
        /* 12 */ "TRAINING_SUPER_JUMP",
        /* 13 */ "TRAINING_BILLBOARD",
        /* 14 */ "TRAINING_SMASH",
        /* 15 */ "TRAINING_BARREL_ROLL",
        /* 16 */ 0,
        /* 17 */ 0,
        /* 18 */ 0,
        /* 19 */ 0,
        /* 20 */ "TRAINING_DANGER_BOOST_FULL",
        /* 21 */ "TRAINING_BURNOUT",
        /* 22 */ "TRAINING_AGGRESSION_TAKEDOWN",
        /* 23 */ "TRAINING_AGGRESSION_LOST_BOOST_CHUNK",
        /* 24 */ "TRAINING_CORRECT_CAR_FOR_CHALLENGE",
        /* 25 */ "TRAINING_WRONG_CAR_FOR_CHALLENGE",
        /* 26 */ "TRAINING_ROAD_RULES_ON",
        /* 27 */ "TRAINING_ROAD_RULES_FORCE_ON",
        /* 28 */ "TRAINING_CRASH_ROAD_RULES_ON",
        /* 29 */ "TRAINING_WON_ROAD_RULE_TIME",
        /* 30 */ "TRAINING_WON_ROAD_RULE_CRASH",
        /* 31 */ "TRAINING_WON_ROAD",
        /* 32 */ 0,
        /* 33 */ 0,
        /* 34 */ "TRAINING_FOUND_CAR_PARK",
        /* 35 */ "TRAINING_USES_E_BRAKE",
        /* 36 */ "TRAINING_FLAT_SPIN",
        /* 37 */ "TRAINING_POWER_PARK",
        /* 38 */ "TRAINING_MAP_INFORMATION",
        /* 39 */ 0,
        /* 40 */ "TRAINING_TAKEDOWN",
        /* 41 */ "TRAINING_INTRO_TO_ONLINE_1",
        /* 42 */ "TRAINING_INTRO_TO_ONLINE_2",
        /* 43 */ "TRAINING_INTRO_TO_ONLINE_3",
        /* 44 */ "TRAINING_WON_ROAD_RULE_ONLINE",
        /* 45 */ "TRAINING_LOST_ROAD_RULE_ONLINE",
        /* 46 */ "TRAINING_USES_PAINT_SHOP",
        /* 47 */ "TRAINING_QUITS_EVENT",
        /* 48 */ 0,
        /* 49 */ "TRAINING_BARREL_ROLL_FAILED",
        /* 50 */ "TRAINING_BOOST",
        /* 51 */ "TRAINING_BOOST",
        /* 52 */ "TRAINING_BOOST",
        /* 53 */ "TRAINING_BOOST",
        /* 54 */ "TRAINING_BOOST",
        /* 55 */ "TRAINING_2ND_WRECK_THROUGH_AUTOREPAIR",
        /* 56 */ 0,
        /* 57 */ 0,
        /* 58 */ "TRAINING_TRY_A_FLAT_SPIN",
        /* 59 */ 0,
        /* 60 */ 0,
        /* 61 */ 0,
        /* 62 */ 0,
        /* 63 */ 0,
        /* 64 */ 0,
        /* 65 */ 0,
        /* 66 */ 0,
        /* 67 */ 0,
        /* 68 */ 0,
        /* 69 */ 0,
        /* 70 */ "ONLINE_WIN_CAR",
        /* 71 */ "TRAFFIC_D_LICENSE",
        /* 72 */ "TRAFFIC_C_LICENSE",
        /* 73 */ "TRAFFIC_B_LICENSE",
        /* 74 */ "TRAFFIC_A_LICENSE",
        /* 75 */ "TRAFFIC_BURN_LICENSE",
        /* 76 */ "TRAFFIC_ELITE_LICENSE",
    };

    // The "general" (timed-tip) table lives in the MUTABLE data segment (dword_, not off_)
    // and is ALL ZERO in the shipped image -- verified over the whole 0x82FAD000..0x82FAF800
    // window, which is uniformly zero, so this is a genuinely blank table and not a reader
    // that missed the segment. That agrees with BrnTrainingTypes.h, where the timed-tip span
    // is empty (E_TRAINING_TYPE_TIMED_TIP_1 == E_TRAINING_TYPE_TIMED_TIP_END == 128, count 0).
    // ⚠️ A zero in the image is not proof nothing writes it at run time; no writer was found,
    // but the search was not exhaustive. Reproduced as the zero-initialised array the image
    // holds -- ConvertTrainingTypeToStringId only indexes it for types >= 128, and the caller
    // NULL-checks, so an unwritten entry is a no-ticker, exactly as on the console.
    // ARTIST 0x82FAE290 is the independent, zero-initialized array in .bss.
    static const char* KAC_GENERAL_TRAINING_TEXT[128];

    // ------------------------------------------------------------------------
    // ConvertTrainingTypeToStringId @0x823AA3B8
    //
    // Maps a training-tip enum to its GUI string-ID. Indices 0..76 select from
    // the "specific" (untimed) table; indices 128..255 select from the
    // "general" (timed-tip) table at offset (index - 128). The gap 77..127 and
    // the unused specific slots return the error sentinel.
    // ------------------------------------------------------------------------
    const char* ConvertTrainingTypeToStringId(BrnProgression::ETrainingType leTrainingType)
    {
        CGS_ASSERT_AT(leTrainingType >= 0 && leTrainingType < BrnProgression::E_TRAINING_TYPE_COUNT,
                   "leTrainingType >= 0 && leTrainingType < BrnProgression::E_TRAINING_TYPE_COUNT", CGS_ARTIST_FILE, 160);

        if (leTrainingType >= 128)
        {
            const s32 ciNumGeneralTrainingStringIDs = sizeof(KAC_GENERAL_TRAINING_TEXT) / sizeof(KAC_GENERAL_TRAINING_TEXT[0]);
            const s32 liIndex = leTrainingType - 128;
            // ARTIST 0x823AA418 retains the timed-tip bounds diagnostic.
            CGS_ASSERT_AT(liIndex < ciNumGeneralTrainingStringIDs, "liIndex < ciNumGeneralTrainingStringIDs", CGS_ARTIST_FILE, 169);
            if (liIndex < ciNumGeneralTrainingStringIDs)
                return KAC_GENERAL_TRAINING_TEXT[liIndex];
        }
        else
        {
            const s32 ciNumSpecificTrainingStringIDs = sizeof(KAC_SPECIFIC_TRAINING_TEXT) / sizeof(KAC_SPECIFIC_TRAINING_TEXT[0]);
            // ARTIST 0x823AA470 retains the specific-tip bounds diagnostic.
            CGS_ASSERT_AT(leTrainingType < ciNumSpecificTrainingStringIDs, "leTrainingType < ciNumSpecificTrainingStringIDs", CGS_ARTIST_FILE, 180);
            // ARTIST 0x823AA48C uses an unsigned bound check before indexing.
            if (static_cast<u32>(leTrainingType) <= static_cast<u32>(ciNumSpecificTrainingStringIDs - 1))
                return KAC_SPECIFIC_TRAINING_TEXT[leTrainingType];
        }

        return "ERROR - UNKNOWN TRAINING TYPE";
    }
} // namespace BrnGame


#include "GameSource/Game/BrnGameModule.hpp"

#include "GameSource/GameState/BrnGameActions.h"                   // the GameStateModuleIO action records + EGameActionType
#include "GameSource/GameState/BrnGameStateModuleIO.h"             // GameStateModuleIO::OutputBuffer (action queue, takedown queue, network interface)
#include "GameSource/GameState/SharedIO/BrnGameActionData.h"       // GameStateModuleIO::GameStats (action 180 payload)
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h" // BrnGameState::GameModeParams (action 23)
#include "GameSource/Network/BrnNetworkModuleIO.h"                  // PostSimulationInputBuffer, NetworkEventQueue
#include "GameSource/Network/BrnNetworkInEventTypeDefs.h"           // the NetworkIn* event records
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"         // TelemetryData, ETelemetryHook
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"    // VariableEventQueue<N,16>
#include "GameShared/GameClasses/Core/CgsAssert.h"                  // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsID.h"                      // CgsIDConvertToString, KI_CGSID_STRING_LEN
#include "GameShared/GameClasses/Core/CgsStringUtils.h"             // CgsCore::StrCpy
#include "SharedClasses/StreetData/BrnChallengeData.h"              // BrnStreetData::ScoreType, ChallengeData

#include <cstring>                                                   // std::memcpy (the console's XMemCpy block copies)

namespace BrnGame
{
    void BrnGameModule::BridgeGameStateToNetwork(
        BrnNetwork::BrnNetworkModuleIO::PostSimulationInputBuffer* lpNetworkInput,
        const BrnGameState::GameStateModuleIO::OutputBuffer*       lpGameStateOutput)
    {
        namespace GsmIO = BrnGameState::GameStateModuleIO;
        namespace NetIO = BrnNetwork::BrnNetworkModuleIO;

        const GsmIO::GameActionQueue* lpInQueue  = lpGameStateOutput->GetGameActionQueue();
        GsmIO::GameActionQueue*       lpOutQueue = lpNetworkInput->GetGameActionQueue();
        CGS_ASSERT_AT(lpInQueue, "lpInQueue", CGS_ARTIST_FILE, 4284);
        CGS_ASSERT_AT(lpOutQueue, "lpOutQueue", CGS_ARTIST_FILE, 4285);

        const CgsModule::Event* lpAction;
        s32 liActionSize;
        s32 liActionType = lpInQueue->GetFirstEvent(&lpAction, &liActionSize);

        while (lpAction != 0)
        {
            // ---- 1. actions the network module reads straight off its own game-action queue ----
            switch (liActionType)
            {
                case GsmIO::E_ACTION_RESET_PLAYER_CAR:
                case GsmIO::E_ACTION_PREPARE_FOR_MODE:
                case GsmIO::E_ACTION_START_MODE_INTRO:
                case GsmIO::E_ACTION_STOP_MODE_INTRO:
                case GsmIO::E_ACTION_MARKED_MAN_LOADED:
                case GsmIO::E_ACTION_START_PLAYING_MODE:
                case GsmIO::E_ACTION_FINISHED_MODE:
                case GsmIO::E_ACTION_SHOW_MODE_RESULTS:
                case GsmIO::E_ACTION_STOP_MODE:
                case GsmIO::E_ACTION_ON_STUNT_ELEMENT_COMPLETE:
                case GsmIO::E_ACTION_CAR_SELECT_ONLINE_SELECT_CAR:
                case GsmIO::E_ACTION_UPDATE_PREPARE_FOR_INVITE:
                case GsmIO::E_ACTION_PERFORM_INVITE:
                case GsmIO::E_ACTION_PLAYER_ELIMINATED:
                case GsmIO::E_ACTION_ACHIEVEMENTS_EARNED:
                case GsmIO::E_ACTION_ONLINE_GAME_RESULT:
                case GsmIO::E_ACTION_ONLINE_ROUND_RESULT:
                case GsmIO::E_ACTION_NETWORK_CAUGHT_FEVER:
                    lpOutQueue->AddEvent(lpAction, liActionType, liActionSize);
                    break;

                default:
                    break;
            }

            // ---- 2. actions translated into network IN-events ----------------------------------
            switch (liActionType)
            {
                case GsmIO::E_ACTION_UPDATE_RICH_PRESENCE:
                {
                    const GsmIO::UpdateRichPresence* lpRichPresenceAction =
                        reinterpret_cast<const GsmIO::UpdateRichPresence*>(lpAction);

                    NetIO::NetworkInUpdateRichPresence lEvent;
                    CgsCore::StrnCpy(lEvent.macRichPresenceString, lpRichPresenceAction->macNewPresenceData,
                                     sizeof(lEvent.macRichPresenceString));
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lEvent);
                    break;
                }

                case GsmIO::E_ACTION_PREPARE_FOR_MODE:
                {
                    const GsmIO::PrepareForModeAction* lpPrepAction =
                        reinterpret_cast<const GsmIO::PrepareForModeAction*>(lpAction);

                    if (lpPrepAction->IsFirstPrepareForMode())
                    {
                        NetIO::NetworkInTelemetryEvent lTeleEvent;
                        const BrnGameState::GameModeParams* lpGameParams = lpPrepAction->GetGameModeParams();
                        const s32  liGameModeType = static_cast<s32>(lpGameParams->GetGameModeType());
                        const bool lbIsOnline     = lpGameParams->mbIsOnline;

                        if (lbIsOnline)
                        {
                            lTeleEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_EVENT_STARTED_ONLINE);
                            lTeleEvent.mEventData.AddParameter(liGameModeType);
                            lTeleEvent.mEventData.AddParameter(static_cast<s32>(lpGameParams->miNumNetworkPlayers));
                        }
                        else
                        {
                            lTeleEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_EVENT_STARTED);
                            lTeleEvent.mEventData.AddParameter(liGameModeType);
                            lTeleEvent.mEventData.AddParameter(lpGameParams->mfProgressionRankAsRatio);
                        }
                        lpNetworkInput->GetNetworkEventQueue()->AddEvent(lTeleEvent);
                    }
                    break;
                }

                case GsmIO::E_ACTION_STOP_MODE:
                {
                    const GsmIO::StopModeAction* lpStopAction =
                        reinterpret_cast<const GsmIO::StopModeAction*>(lpAction);

                    // +0x13 is the abort-due-to-disconnects flag, +0x11 the has-aborted flag
                    // (reference member order of StopModeAction).
                    NetIO::NetworkInTelemetryEvent lTeleEvent;
                    if (lpStopAction->mu8Field13)
                    {
                        lTeleEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_EVENT_DISCONNECT);
                    }
                    else if (lpStopAction->mu8Field11)
                    {
                        lTeleEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_EVENT_QUIT);
                    }
                    else
                    {
                        lTeleEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_EVENT_FINISHED);
                    }
                    lTeleEvent.mEventData.AddParameter(static_cast<s32>(lpStopAction->meGameModeType));
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lTeleEvent);
                    break;
                }

                case GsmIO::E_ACTION_SEND_TELEMETRY:
                {
                    NetIO::NetworkInTelemetryEvent lTeleEvent;
                    const GsmIO::TelemetryAction* lpTeleAction;

                    lpTeleAction = reinterpret_cast<const GsmIO::TelemetryAction*>(lpAction);

                    lTeleEvent.mEventData = lpTeleAction->mEventData;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lTeleEvent);
                    break;
                }

                case GsmIO::E_ACTION_ROAD_RULES_CHALLENGE_SCORES:
                {
                    u32 luTimestamp;
                    NetIO::NetworkInRoadRulesDataEvent lRoadRulesScoresEvent;
                    const GsmIO::RoadRulesChallengeScoresAction* lpRoadRulesScoresAction;

                    lpRoadRulesScoresAction = reinterpret_cast<const GsmIO::RoadRulesChallengeScoresAction*>(lpAction);

                    luTimestamp = lpRoadRulesScoresAction->GetTimeStampOfLastRoadRulesDownload();
                    lRoadRulesScoresEvent.Construct(lpRoadRulesScoresAction->GetRoadRulesID(),
                                                    luTimestamp,
                                                    lpRoadRulesScoresAction->GetStreetManager());
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lRoadRulesScoresEvent);
                    break;
                }

                case GsmIO::E_ACTION_ROAD_RULES_PERSONAL_BEST:
                {
                    BrnStreetData::ScoreType leScoreType;
                    NetIO::NetworkInRoadRulesPBEvent lRoadRulesPersonalBestEvent;
                    const GsmIO::RoadRulesPersonalBestAction* lpRoadRulesPersonalBestAction;

                    lpRoadRulesPersonalBestAction = reinterpret_cast<const GsmIO::RoadRulesPersonalBestAction*>(lpAction);

                    lRoadRulesPersonalBestEvent.mPersonalBestScore.Copy(&lpRoadRulesPersonalBestAction->mPersonalBestScore);
                    lRoadRulesPersonalBestEvent.mChallengeIndex      = lpRoadRulesPersonalBestAction->mChallengeIndex;
                    lRoadRulesPersonalBestEvent.mbLobbyPersonalBest  = lpRoadRulesPersonalBestAction->mbLobbyPersonalBest;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lRoadRulesPersonalBestEvent);

                    // One telemetry record per score type the new personal best carries.
                    for (leScoreType = BrnStreetData::E_SCORE_TYPE_START;
                         leScoreType < BrnStreetData::E_SCORE_TYPE_COUNT;
                         leScoreType++)
                    {
                        if (!lRoadRulesPersonalBestEvent.mPersonalBestScore.ContainsData(leScoreType))
                        {
                            continue;
                        }

                        NetIO::NetworkInTelemetryEvent lTelemetryEvent;
                        switch (leScoreType)
                        {
                            case BrnStreetData::E_SCORE_TYPE_TIME:
                                lTelemetryEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_ROAD_RULES_NEW_PB_TIME);
                                break;
                            case BrnStreetData::E_SCORE_TYPE_CRASH:
                                lTelemetryEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_ROAD_RULES_NEW_PB_CRASH);
                                break;
                            default:
                                CGS_FAIL_STREAM_AT("Telemetry can't report this unknown road rules type", CGS_ARTIST_FILE, 4462);
                                break;
                        }
                        lTelemetryEvent.mEventData.AddParameter(static_cast<s32>(lpRoadRulesPersonalBestAction->mChallengeIndex));
                        lTelemetryEvent.mEventData.AddParameter(
                            lRoadRulesPersonalBestEvent.mPersonalBestScore.GetScore(leScoreType));
                        lpNetworkInput->GetNetworkEventQueue()->AddEvent(lTelemetryEvent);
                    }
                    break;
                }

                case GsmIO::E_ACTION_GUI_UPDATE_PLAYER_CAR_ID:
                {
                    NetIO::NetworkInTelemetryEvent lTeleEvent;
                    const GsmIO::GuiUpdatePlayerCarIDAction* lpCarUpdateAction =
                        reinterpret_cast<const GsmIO::GuiUpdatePlayerCarIDAction*>(lpAction);

                    lTeleEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_EVENT_CAR_MODEL);
                    lTeleEvent.mEventData.AddParameter(lpCarUpdateAction->mPlayerCarID);
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lTeleEvent);
                    break;
                }

                case GsmIO::E_ACTION_FINISHED_MODE:
                {
                    const GsmIO::FinishedModeAction* lpModeResultsAction;
                    NetIO::NetworkInTelemetryEvent lTeleEvent;

                    lpModeResultsAction = reinterpret_cast<const GsmIO::FinishedModeAction*>(lpAction);
                    CGS_ASSERT_AT(lpModeResultsAction, "lpModeResultsAction", CGS_ARTIST_FILE, 4497);

                    if (lpModeResultsAction->mbTimedOut)
                    {
                        lTeleEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_GAME_FINISH_TIMEOUT);
                        lTeleEvent.mEventData.AddParameter(static_cast<s32>(lpModeResultsAction->mfDistanceFromFinish));
                    }
                    else
                    {
                        lTeleEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_GAME_FINISH_TIME);
                        lTeleEvent.mEventData.AddParameter(lpModeResultsAction->mFinishTime);
                    }
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lTeleEvent);
                    break;
                }

                case GsmIO::E_ACTION_BODY_SHOP_DRIVE_THRU:
                {
                    NetIO::NetworkInTelemetryEvent lTelemeteryEvent;
                    lTelemeteryEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_DRIVE_THRU_BODY_SHOP);
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lTelemeteryEvent);
                    break;
                }

                case GsmIO::E_ACTION_PAINT_SHOP_DRIVE_THRU:
                {
                    NetIO::NetworkInTelemetryEvent lTelemeteryEvent;
                    lTelemeteryEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_DRIVE_THRU_PAINT_SHOP);
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lTelemeteryEvent);
                    break;
                }

                case GsmIO::E_ACTION_DRIVE_THRU_JUNK_YARD:
                {
                    const GsmIO::DriveThruJunkYardAction* lpJunkYardAction =
                        reinterpret_cast<const GsmIO::DriveThruJunkYardAction*>(lpAction);
                    if (lpJunkYardAction->mbIsInJunkYard)
                    {
                        NetIO::NetworkInTelemetryEvent lTelemeteryEvent;
                        lTelemeteryEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_DRIVE_THRU_JUNK_YARD);
                        lpNetworkInput->GetNetworkEventQueue()->AddEvent(lTelemeteryEvent);
                    }
                    break;
                }

                case GsmIO::E_ACTION_GAS_STATION_DRIVE_THRU:
                {
                    NetIO::NetworkInTelemetryEvent lTelemeteryEvent;
                    lTelemeteryEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_DRIVE_THRU_GAS_STATION);
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lTelemeteryEvent);
                    break;
                }

                case GsmIO::E_ACTION_PAYBACK_MUGSHOT:
                {
                    NetIO::NetworkInPaybackMugshotEvent lPaybackMugshotEvent;
                    const GsmIO::PaybackMugshotAction* lpPaybackMugshotAction;

                    lpPaybackMugshotAction = reinterpret_cast<const GsmIO::PaybackMugshotAction*>(lpAction);
                    CGS_ASSERT_AT(lpPaybackMugshotAction, "lpPaybackMugshotAction", CGS_ARTIST_FILE, 4558);

                    lPaybackMugshotEvent.meMugshotResponse                = lpPaybackMugshotAction->meMugshotResponse;
                    lPaybackMugshotEvent.meTakedownAggressorIndex         = lpPaybackMugshotAction->meTakedownAggressorIndex;
                    lPaybackMugshotEvent.meTakedownVictimIndex            = lpPaybackMugshotAction->meTakedownVictimIndex;
                    lPaybackMugshotEvent.meMugshotType                    = lpPaybackMugshotAction->meImageType;
                    lPaybackMugshotEvent.mbIsTakedownAggressorLocalPlayer = lpPaybackMugshotAction->mbIsTakedownAggressorLocalPlayer;
                    lPaybackMugshotEvent.mbMugshotRequiresBroadcast       = lpPaybackMugshotAction->mbMugshotRequiresBroadcast;
                    lPaybackMugshotEvent.mRoadRuleBeatenRoadID            = lpPaybackMugshotAction->mRoadRuleBeatenRoadID;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lPaybackMugshotEvent);
                    break;
                }

                case GsmIO::E_ACTION_ABORT_MUGSHOT_CAPTURE:
                {
                    // An empty signal event; its single byte is never written.
                    NetIO::NetworkInAbortMugshotCaptureEvent lAbortCaptureEvent;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lAbortCaptureEvent);
                    break;
                }

                case GsmIO::E_ACTION_GAME_STATS_RESPONSE:
                {
                    // The action's payload is the GameStats record itself (see the enumerator's
                    // note in BrnGameActions.h).
                    typedef GsmIO::GameStats GS;
                    NetIO::NetworkInOfflineProgression lNetworkProgressionEvent;
                    const GS* lpGameStats =
                        reinterpret_cast<const GS*>(lpAction);

                    lNetworkProgressionEvent.mOfflineProgression.miTotalTime = lpGameStats->GetValue(GS::E_INT_VALUE_TYPE_TIME_PLAYED);
                    lNetworkProgressionEvent.mOfflineProgression.miTotalDistance = lpGameStats->GetValue(GS::E_INT_VALUE_TYPE_DISTANCE_DRIVEN_OFFLINE);
                    lNetworkProgressionEvent.mOfflineProgression.miTakedowns = lpGameStats->GetValue(GS::E_INT_VALUE_TYPE_TAKEDOWNS);
                    lNetworkProgressionEvent.mOfflineProgression.mi16Jumps = static_cast<s16>(lpGameStats->GetValue(GS::E_INT_VALUE_TYPE_JUMPS));
                    lNetworkProgressionEvent.mOfflineProgression.mi16Smashes = static_cast<s16>(lpGameStats->GetValue(GS::E_INT_VALUE_TYPE_SMASHES));
                    lNetworkProgressionEvent.mOfflineProgression.mi16Stunts = static_cast<s16>(lpGameStats->GetValue(GS::E_INT_VALUE_TYPE_STUNTS));
                    lNetworkProgressionEvent.mOfflineProgression.mi8CarsCollected = static_cast<s8>(lpGameStats->GetValue(GS::E_INT_VALUE_TYPE_CARS_COLLECTED));
                    lNetworkProgressionEvent.mOfflineProgression.mi8TimeRoadRulesWon = static_cast<s8>(lpGameStats->GetRoadsRuledCount(BrnStreetData::E_SCORE_TYPE_TIME));
                    lNetworkProgressionEvent.mOfflineProgression.mi8CrashRoadRulesWon = static_cast<s8>(lpGameStats->GetRoadsRuledCount(BrnStreetData::E_SCORE_TYPE_CRASH));
                    lNetworkProgressionEvent.mOfflineProgression.mi8AchievementsEarnt = static_cast<s8>(lpGameStats->GetValue(GS::E_INT_VALUE_TYPE_ACHIEVEMENTS));
                    CgsIDConvertToString(lpGameStats->GetValue(GS::E_ID_VALUE_TYPE_FAVOURITE_CAR), lNetworkProgressionEvent.mOfflineProgression.macFavouriteCar);
                    CgsIDConvertToString(lpGameStats->GetValue(GS::E_ID_VALUE_TYPE_FORGOTTEN_CAR), lNetworkProgressionEvent.mOfflineProgression.macForgottenCar);
                    CgsIDConvertToString(lpGameStats->GetValue(GS::E_ID_VALUE_TYPE_NEMESIS), lNetworkProgressionEvent.mOfflineProgression.macNemesis);
                    lNetworkProgressionEvent.miFreeburnChallengeSuccessCount =
                        lpGameStats->GetValue(GS::E_INT_VALUE_TYPE_FREEBURN_CHALLENGES_COMPLETE);

                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lNetworkProgressionEvent);
                    break;
                }

                case GsmIO::E_ACTION_PAYBACK_ACTIVATED:
                {
                    NetIO::NetworkInPaybackIntialised lNetworkPaybackEvent;
                    const GsmIO::PaybackActivatedAction* lpPaybackAction;

                    lpPaybackAction = reinterpret_cast<const GsmIO::PaybackActivatedAction*>(lpAction);
                    CGS_ASSERT_AT(lpPaybackAction, "lpPaybackAction", CGS_ARTIST_FILE, 4625);

                    lNetworkPaybackEvent.mePaybackAggressorIndex = lpPaybackAction->mePaybackAggressorIndex;
                    lNetworkPaybackEvent.mePaybackVictimIndex    = lpPaybackAction->mePaybackVictimIndex;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lNetworkPaybackEvent);
                    break;
                }

                case GsmIO::E_ACTION_SWITCH_BURNING_HOME_RUN_RUNNER:
                {
                    NetIO::NetworkInSwitchBurningHomeRunRunner lNetworkSwitchEvent;
                    const GsmIO::SwitchBurningHomeRunRunnerAction* lpSwitchAction;

                    lpSwitchAction = reinterpret_cast<const GsmIO::SwitchBurningHomeRunRunnerAction*>(lpAction);
                    CGS_ASSERT_AT(lpSwitchAction, "lpSwitchAction", CGS_ARTIST_FILE, 4639);

                    lNetworkSwitchEvent.mNewRunnerID = lpSwitchAction->mNewRunnerPlayerID;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lNetworkSwitchEvent);
                    break;
                }

                case GsmIO::E_ACTION_BURNOUT_SKILLZ:
                {
                    NetIO::NetworkInBurnoutSkillzEvent lNetworkSkillzEvent;
                    const GsmIO::BurnoutSkillzAction* lpGameStateSkillzAction;

                    lpGameStateSkillzAction = reinterpret_cast<const GsmIO::BurnoutSkillzAction*>(lpAction);
                    CGS_ASSERT_AT(lpGameStateSkillzAction, "lpGameStateSkillzAction", CGS_ARTIST_FILE, 4653);

                    lNetworkSkillzEvent.mPlayerID      = lpGameStateSkillzAction->mNetworkPlayerID;
                    lNetworkSkillzEvent.mNewSkillzData = lpGameStateSkillzAction->mBurnoutSkillzData;

                    const s32 liActionFlags = lpGameStateSkillzAction->miActionFlags;
                    if ((liActionFlags & GsmIO::BurnoutSkillzAction::KI_ACTION_TYPE_SEND_TO_SINGLE_PLAYER) ==
                        GsmIO::BurnoutSkillzAction::KI_ACTION_TYPE_SEND_TO_SINGLE_PLAYER)
                    {
                        lNetworkSkillzEvent.meEventType =
                            NetIO::NetworkInBurnoutSkillzEvent::E_EVENT_TYPE_SEND_TO_A_SPECIFIC_PLAYER;
                        lpNetworkInput->GetNetworkEventQueue()->AddEvent(lNetworkSkillzEvent);
                    }
                    else if ((liActionFlags & GsmIO::BurnoutSkillzAction::KI_ACTION_TYPE_SEND_TO_ALL_PLAYERS) ==
                             GsmIO::BurnoutSkillzAction::KI_ACTION_TYPE_SEND_TO_ALL_PLAYERS)
                    {
                        lNetworkSkillzEvent.meEventType =
                            NetIO::NetworkInBurnoutSkillzEvent::E_EVENT_TYPE_SEND_TO_ALL_PLAYERS;
                        lpNetworkInput->GetNetworkEventQueue()->AddEvent(lNetworkSkillzEvent);
                    }
                    break;
                }

                case GsmIO::E_ACTION_SHOWTIME_UPDATE:
                {
                    NetIO::NetworkInShowtimeUpdateEvent lNetworkShowtimeUpdateEvent;
                    const GsmIO::ShowtimeUpdateAction* lpShowtimeUpdateAction;

                    lpShowtimeUpdateAction = reinterpret_cast<const GsmIO::ShowtimeUpdateAction*>(lpAction);
                    CGS_ASSERT_AT(lpShowtimeUpdateAction, "lpShowtimeUpdateAction", CGS_ARTIST_FILE, 4677);

                    lNetworkShowtimeUpdateEvent.mPlayerID       = lpShowtimeUpdateAction->mNetworkPlayerID;
                    lNetworkShowtimeUpdateEvent.miShowtimeScore = lpShowtimeUpdateAction->miShowtimeScore;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lNetworkShowtimeUpdateEvent);
                    break;
                }

                case GsmIO::E_ACTION_SHOWTIME_MODE_SWITCH:
                {
                    NetIO::NetworkInShowtimeSwitchEvent lNetworkShowtimeModeSwitchEvent;
                    const GsmIO::ShowtimeModeSwitchAction* lpShowtimeModeSwitchAction;

                    lpShowtimeModeSwitchAction = reinterpret_cast<const GsmIO::ShowtimeModeSwitchAction*>(lpAction);
                    CGS_ASSERT_AT(lpShowtimeModeSwitchAction, "lpShowtimeModeSwitchAction", CGS_ARTIST_FILE, 4693);

                    lNetworkShowtimeModeSwitchEvent.mPlayerID             = lpShowtimeModeSwitchAction->mNetworkPlayerID;
                    lNetworkShowtimeModeSwitchEvent.miFinalShowtimeScore = lpShowtimeModeSwitchAction->miFinalShowtimeScore;
                    lNetworkShowtimeModeSwitchEvent.mbEnteringShowtime   = lpShowtimeModeSwitchAction->mbEnteringShowtime;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lNetworkShowtimeModeSwitchEvent);
                    break;
                }

                case GsmIO::E_ACTION_FREEBURN_CHALLENGE:
                {
                    const GsmIO::FreeburnChallengeAction* lpChallengeAction =
                        reinterpret_cast<const GsmIO::FreeburnChallengeAction*>(lpAction);
                    CGS_ASSERT_AT(lpChallengeAction, "lpChallengeAction", CGS_ARTIST_FILE, 4707);

                    if (!lpChallengeAction->mbAbortingToStartNewChallenge &&
                        lpChallengeAction->meEventType != NetIO::E_CHALLENGE_EVENT_RESULTS_FINISHED)
                    {
                        // mPlayerID is left unset: the network side stamps it.
                        NetIO::NetworkInFreeburnChallengeEvent lChallengeEvent;
                        lChallengeEvent.meEventType                    =
                            static_cast<NetIO::EChallengeEventType>(lpChallengeAction->meEventType);
                        lChallengeEvent.meChallengeStatus              = lpChallengeAction->meChallengeStatus;
                        lChallengeEvent.mChallengeID                   = lpChallengeAction->mChallengeID;
                        lChallengeEvent.miActionIndex                  = lpChallengeAction->miActionIndex;
                        lChallengeEvent.miNumberOfCompletedChallenges  = lpChallengeAction->miNumChallengesComplete;
                        lpNetworkInput->GetNetworkEventQueue()->AddEvent(lChallengeEvent);
                    }

                    switch (lpChallengeAction->meEventType)
                    {
                        case NetIO::E_CHALLENGE_EVENT_TRIGGERED:
                        {
                            NetIO::NetworkInTelemetryEvent lTelemetryEvent;
                            lTelemetryEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_NETWORK_CHALLENGE_STARTED);
                            lTelemetryEvent.mEventData.AddParameter(static_cast<u32>(lpChallengeAction->mChallengeID));
                            lpNetworkInput->GetNetworkEventQueue()->AddEvent(lTelemetryEvent);
                            break;
                        }

                        case NetIO::E_CHALLENGE_EVENT_ENDED:
                        {
                            NetIO::NetworkInTelemetryEvent lTelemetryEvent;
                            lTelemetryEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_NETWORK_CHALLENGE_FINISHED);
                            lTelemetryEvent.mEventData.AddParameter(static_cast<u32>(lpChallengeAction->mChallengeID));
                            lTelemetryEvent.mEventData.AddParameter(static_cast<s32>(lpChallengeAction->meChallengeStatus));
                            lpNetworkInput->GetNetworkEventQueue()->AddEvent(lTelemetryEvent);
                            break;
                        }

                        default:
                            break;
                    }
                    break;
                }

                case GsmIO::E_ACTION_FREEBURN_CHALLENGE_COMPLETION_STATUS:
                {
                    NetIO::NetworkInFburnChallengeStatusEvent lFburnChallengeStatusEvent;
                    const GsmIO::FburnChallengeStatusAction* lpFburnChallengeStatusAction;

                    lpFburnChallengeStatusAction = reinterpret_cast<const GsmIO::FburnChallengeStatusAction*>(lpAction);
                    CGS_ASSERT_AT(lpFburnChallengeStatusAction, "lpFburnChallengeStatusAction", CGS_ARTIST_FILE, 4760);

                    lFburnChallengeStatusEvent.mCompletedChallenges = lpFburnChallengeStatusAction->mCompletedChallenges;
                    lFburnChallengeStatusEvent.mPlayerID            = lpFburnChallengeStatusAction->mPlayerID;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lFburnChallengeStatusEvent);
                    break;
                }

                case GsmIO::E_ACTION_FREEBURN_CHALLENGE_SUCCESS_UPDATE:
                {
                    NetIO::NetworkInFburnSuccessUpdateEvent lFburnChallengeSuccessUpdateEvent;
                    const GsmIO::FburnChallengeSuccessUpdateAction* lpFburnChallengeSuccessUpdateAction;

                    lpFburnChallengeSuccessUpdateAction = reinterpret_cast<const GsmIO::FburnChallengeSuccessUpdateAction*>(lpAction);
                    CGS_ASSERT_AT(lpFburnChallengeSuccessUpdateAction, "lpFburnChallengeSuccessUpdateAction", CGS_ARTIST_FILE, 4777);

                    lFburnChallengeSuccessUpdateEvent.mChallengeSuccessUpdate =
                        lpFburnChallengeSuccessUpdateAction->mChallengeSuccessUpdate;
                    lFburnChallengeSuccessUpdateEvent.miActionIndex = lpFburnChallengeSuccessUpdateAction->miActionIndex;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lFburnChallengeSuccessUpdateEvent);
                    break;
                }

                case GsmIO::E_ACTION_FREEBURN_CHALLENGE_SUCCESS:
                {
                    NetIO::NetworkInFburnChallengeSuccessEvent lFburnChallengeSuccessEvent;
                    const GsmIO::FburnChallengeSuccessAction* lpFburnChallengeSuccessAction;

                    lpFburnChallengeSuccessAction = reinterpret_cast<const GsmIO::FburnChallengeSuccessAction*>(lpAction);
                    CGS_ASSERT_AT(lpFburnChallengeSuccessAction, "lpFburnChallengeSuccessAction", CGS_ARTIST_FILE, 4794);

                    CgsCore::MemCpy(lFburnChallengeSuccessEvent.mafActionScores,
                                lpFburnChallengeSuccessAction->mafActionScores,
                                sizeof(lFburnChallengeSuccessEvent.mafActionScores));
                    CgsCore::MemCpy(lFburnChallengeSuccessEvent.mabSuccessfulActions,
                                lpFburnChallengeSuccessAction->mabSuccessfulActions,
                                sizeof(lFburnChallengeSuccessEvent.mabSuccessfulActions));
                    CgsCore::MemCpy(lFburnChallengeSuccessEvent.mabAccumulationThisFrame,
                                lpFburnChallengeSuccessAction->mabAccumulationThisFrame,
                                sizeof(lFburnChallengeSuccessEvent.mabAccumulationThisFrame));
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lFburnChallengeSuccessEvent);
                    break;
                }

                case GsmIO::E_ACTION_ACTIVE_FREEBURN_CHALLENGE:
                {
                    NetIO::NetworkInActiveFburnChallengeEvent lActiveFburnChallengeEvent;
                    const GsmIO::ActiveFburnChallengeAction* lpActiveFburnChallengeAction;

                    lpActiveFburnChallengeAction = reinterpret_cast<const GsmIO::ActiveFburnChallengeAction*>(lpAction);
                    CGS_ASSERT_AT(lpActiveFburnChallengeAction, "lpActiveFburnChallengeAction", CGS_ARTIST_FILE, 4818);

                    lActiveFburnChallengeEvent.mChallengeID             = lpActiveFburnChallengeAction->mChallengeID;
                    lActiveFburnChallengeEvent.mPlayerToSendToID        = lpActiveFburnChallengeAction->mPlayerToSendToID;
                    lActiveFburnChallengeEvent.miNumPlayersInChallenge  = lpActiveFburnChallengeAction->miNumPlayersInChallenge;
                    CgsCore::MemCpy(lActiveFburnChallengeEvent.maePlayersInChallengeARCI,
                                lpActiveFburnChallengeAction->maePlayersInChallengeARCI,
                                sizeof(lActiveFburnChallengeEvent.maePlayersInChallengeARCI));
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lActiveFburnChallengeEvent);
                    break;
                }

                case GsmIO::E_ACTION_WORLD_REGION_CHANGE:
                {
                    const GsmIO::WorldRegionChangeAction* lpWorldRegionChangeAction =
                        reinterpret_cast<const GsmIO::WorldRegionChangeAction*>(lpAction);

                    NetIO::NetworkInChangeDistrictEvent lChangeDistrict;
                    lChangeDistrict.mNewWorldRegion = lpWorldRegionChangeAction->mNewWorldRegion;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lChangeDistrict);
                    break;
                }

                case GsmIO::E_ACTION_DXT_DECODE_IMAGE:
                {
                    NetIO::NetworkInDxtDecodeImageEvent lDxtDecodeImageEvent;
                    const GsmIO::DXTDecodeImageAction* lpDxtDecodeImageAction;

                    lpDxtDecodeImageAction = reinterpret_cast<const GsmIO::DXTDecodeImageAction*>(lpAction);
                    CGS_ASSERT_AT(lpDxtDecodeImageAction, "lpDxtDecodeImageAction", CGS_ARTIST_FILE, 4850);

                    lDxtDecodeImageEvent.mpTextureToDecode = lpDxtDecodeImageAction->mpTextureToDecode;
                    lDxtDecodeImageEvent.mPlayerName       = lpDxtDecodeImageAction->mPlayerName;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lDxtDecodeImageEvent);
                    break;
                }

                case GsmIO::E_ACTION_PAYBACK_SUCCEEDED:
                {
                    CGS_ASSERT_AT(lpAction, "lpAction", CGS_ARTIST_FILE, 4866);
                    NetIO::NetworkInPaybackSucceeded lPaybackSucceededEvent;
                    const GsmIO::PaybackSucceededAction* lpPaybackAction;

                    lpPaybackAction = reinterpret_cast<const GsmIO::PaybackSucceededAction*>(lpAction);

                    lPaybackSucceededEvent.mePaybackVictimIndex    = lpPaybackAction->mePaybackVictimIndex;
                    lPaybackSucceededEvent.mePaybackAggressorIndex = lpPaybackAction->mePaybackAggressorIndex;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lPaybackSucceededEvent);
                    break;
                }

                case GsmIO::E_ACTION_RACE_CAR_REACHED_CHECKPOINT:
                {
                    const GsmIO::RaceCarReachedCheckpointAction* lpCheckpointAction;

                    lpCheckpointAction = reinterpret_cast<const GsmIO::RaceCarReachedCheckpointAction*>(lpAction);
                    CGS_ASSERT_AT(lpCheckpointAction, "lpCheckpointAction", CGS_ARTIST_FILE, 4880);

                    if (lpCheckpointAction->mbIsLocalPlayer)
                    {
                        NetIO::NetworkInLocalPlayerReachesCheckpoint lCheckpointEvent;
                        lCheckpointEvent.miCheckpointIndex = lpCheckpointAction->miCheckPointIndex;
                        lpNetworkInput->GetNetworkEventQueue()->AddEvent(lCheckpointEvent);
                    }
                    break;
                }

                case GsmIO::E_ACTION_REQUEST_GAMERCARD:
                {
                    NetIO::NetworkInShowGamerCard lShowGamerCardEvent;
                    const GsmIO::RequestGamerCardAction* lpGamerCardAction;

                    lpGamerCardAction = reinterpret_cast<const GsmIO::RequestGamerCardAction*>(lpAction);
                    CGS_ASSERT_AT(lpGamerCardAction, "lpGamerCardAction", CGS_ARTIST_FILE, 4911);

                    lShowGamerCardEvent.mPlayerName = lpGamerCardAction->mPlayerName;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lShowGamerCardEvent);
                    break;
                }

                case GsmIO::E_ACTION_ROAD_RULES_OVERWRITE_SERVER_RECORD:
                {
                    // An empty signal event; its single byte is never written.
                    NetIO::NetworkInRoadRulesOverwriteServerRecord lOverwriteServerRoadRulesEvent;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lOverwriteServerRoadRulesEvent);
                    break;
                }

                case GsmIO::E_ACTION_STUNT_SCORE_UPDATED:
                {
                    // No assert on this arm.
                    NetIO::NetworkInStuntScoreUpdatedEvent lStuntScoreUpdatedEvent;
                    const GsmIO::StuntScoreUpdatedAction* lpStuntScoreAction;

                    lpStuntScoreAction = reinterpret_cast<const GsmIO::StuntScoreUpdatedAction*>(lpAction);

                    lStuntScoreUpdatedEvent.miStuntScore = lpStuntScoreAction->miStuntScore;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lStuntScoreUpdatedEvent);
                    break;
                }

                case GsmIO::E_ACTION_EVENT_SCORE_TO_UPLOAD:
                {
                    NetIO::NetworkInScoreLeaderboardEvent lScoreLeaderboardEvent;
                    const GsmIO::ModeScoreLeaderboardAction* lpModeScoreLeaderboardAction;

                    lpModeScoreLeaderboardAction = reinterpret_cast<const GsmIO::ModeScoreLeaderboardAction*>(lpAction);
                    CGS_ASSERT_AT(lpModeScoreLeaderboardAction, "lpModeScoreLeaderboardAction", CGS_ARTIST_FILE, 4939);

                    lScoreLeaderboardEvent.mEventID       = lpModeScoreLeaderboardAction->mEventID;
                    lScoreLeaderboardEvent.meGameModeType = static_cast<s32>(lpModeScoreLeaderboardAction->meGameModeType);
                    lScoreLeaderboardEvent.miScore        = lpModeScoreLeaderboardAction->miScore;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lScoreLeaderboardEvent);
                    break;
                }

                case GsmIO::E_ACTION_NON_UPLOADED_MODE_SCORES:
                {
                    NetIO::NetworkInNonUploadedScoresEvent lNonUploadedScoresEvent;
                    const GsmIO::NonUploadedModeScoresAction* lpNonUploadedModeScoresAction;

                    lpNonUploadedModeScoresAction = reinterpret_cast<const GsmIO::NonUploadedModeScoresAction*>(lpAction);
                    CGS_ASSERT_AT(lpNonUploadedModeScoresAction, "lpNonUploadedModeScoresAction", CGS_ARTIST_FILE, 4959);

                    lNonUploadedScoresEvent.mpNonUploadedScores = lpNonUploadedModeScoresAction->mpNonUploadedScores;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lNonUploadedScoresEvent);
                    break;
                }

                case GsmIO::E_ACTION_STUNT_MULTIPLIER:
                {
                    NetIO::NetworkInStuntMultiplierEvent lStuntMultiplierEvent;
                    const GsmIO::StuntMultiplierAction* lpStuntMultiplierAction;

                    lpStuntMultiplierAction = reinterpret_cast<const GsmIO::StuntMultiplierAction*>(lpAction);
                    CGS_ASSERT_AT(lpStuntMultiplierAction, "lpStuntMultiplierAction", CGS_ARTIST_FILE, 4977);

                    // One 8-byte copy on the console.
                    lStuntMultiplierEvent.mMultiplierInfo = lpStuntMultiplierAction->mMultiplierInfo;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lStuntMultiplierEvent);
                    break;
                }

                case GsmIO::E_ACTION_SHOW_GAMERCARD_FOR_XUID:
                {
                    NetIO::NetworkInShowGamerCardForXuidEvent lShowGamerCardEvent;
                    const GsmIO::ShowGamerCardForXuidAction* lpGamerCardAction;

                    lpGamerCardAction = reinterpret_cast<const GsmIO::ShowGamerCardForXuidAction*>(lpAction);
                    CGS_ASSERT_AT(lpGamerCardAction, "lpGamerCardAction", CGS_ARTIST_FILE, 4995);

                    lShowGamerCardEvent.mu64Xuid = lpGamerCardAction->mu64Xuid;
                    lpNetworkInput->GetNetworkEventQueue()->AddEvent(lShowGamerCardEvent);
                    break;
                }

                default:
                    break;
            }

            liActionType = lpInQueue->GetNextEvent(lpAction, &lpAction, &liActionSize);
        }

        // The output accessor hands the takedown queue out as the forward-declared
        // TakedownEventOutputQueueType; the payload behind it is the committed
        // EventQueue<BrnGameState::TakedownEvent, 8> that AppendTakedownQueue takes (the same
        // cross-home cast BridgeGameStateToWorld carries).
        lpNetworkInput->AppendTakedownQueue(
            reinterpret_cast<const NetIO::PostSimulationInputBuffer::TakedownEventQueue*>(
                lpGameStateOutput->GetTakedownEventOutputQueue()));
        lpNetworkInput->AppendGameStateToNetworkInterface(lpGameStateOutput->GetGameStateToNetworkInterface());
    }
}
