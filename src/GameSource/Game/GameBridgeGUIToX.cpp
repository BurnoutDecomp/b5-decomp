#include "GameSource/Game/BrnGameModule.hpp"
#include "GameSource/Game/GameBridgeGUIToX.h"
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIO.h"   // DirectorIO::InputBuffer (BridgeGuiToDirector)
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Replays/BrnReplayModuleIO.h"
#include "GameSource/Replays/BrnReplayRequestInterface.h"
#include "GameSource/Replays/BrnReplayBaseSerialiser.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"               // CgsCore::SPrintf (telemetry "%i")
#include "GameShared/GameClasses/Development/CgsStrStream.h"          // CgsDev::StrStream (the invite-action assert)
#include "GameSource/GameState/BrnCgsPlayerName.h"                    // CgsNetwork::PlayerName
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"           // TelemetryData, ETelemetryHook
#include "GameSource/Network/BrnNetworkModuleIO.h"                     // NetworkEventQueue
#include "GameSource/Network/BrnNetworkInEventTypeDefs.h"             // the typed network IN-event leaves
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/GameBridgeGUIToX.cpp"
#include <cstring>   // std::memcpy (the console's memcpy block-copies)

// GUI-output bridge family (reference home GameSource/Game/GameBridgeGUIToX.cpp). Each bridge
// walks the GUI output buffer's out-event queue (VariableEventQueue<18432,16> at +0x814, via
// GetGuiOutEventQueue) and republishes or translates the queued GUI events into a downstream
// module's INPUT buffer.
//

namespace BrnGame
{
    // ARTIST 0x823CBF70 (DWARF GameBridgeGUIToX.cpp:1384): the front end's requests to the director. Each arm raises one
    // published flag or stores one payload word; MainDirector::PostGuiUpdate 0x82236F88 reads them back.
    void BrnGameModule::BridgeGuiToDirector(BrnDirector::DirectorIO::InputBuffer* lpDirectorInputBuffer,
                                            const CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutputBuffer)
    {
        const CgsModule::VariableEventQueue<18432, 16>* lpGuiEventQueue = lpGuiOutputBuffer->GetOutEventQueue();

        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventType = lpGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventType)
            {
                case 191:
                {
                    const BrnGui::GuiEventActivateCrashNav* lpActivateCrashNavEvent =
                        reinterpret_cast<const BrnGui::GuiEventActivateCrashNav*>(lpEvent);
                    if (static_cast<s32>(lpActivateCrashNavEvent->muParam) != 2)
                    {
                        if (lpActivateCrashNavEvent->muActivate == 0)
                        {
                            lpDirectorInputBuffer->SetGotCrashNavShownEvent();
                        }
                        else if (lpActivateCrashNavEvent->muActivate == 1)
                        {
                            lpDirectorInputBuffer->SetGotCrashNavHiddenEvent();
                        }
                    }
                    break;
                }

                case 501:
                {
                    const BrnGui::GuiPFXHookEnumeration* lpEnumeration =
                        reinterpret_cast<const BrnGui::GuiPFXHookEnumeration*>(lpEvent);
                    lpDirectorInputBuffer->SetHookEnumeration(lpEnumeration);
                    break;
                }

                case 192:
                {
                    const BrnGui::GuiEventActivateCarSelect* lpActivateCarSelect =
                        reinterpret_cast<const BrnGui::GuiEventActivateCarSelect*>(lpEvent);
                    if (static_cast<s32>(lpActivateCarSelect->meState) == 4
                        && static_cast<s32>(lpActivateCarSelect->meCarSelectType) == 1)
                    {
                        lpDirectorInputBuffer->SetEndOfCarSelect();
                    }
                    break;
                }

                case 298:
                    if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint
                            << "Handle new rival camera presentation stuff here - over to you, Big E...\n";
                    }
                    break;

                case 475:
                {
                    const BrnGui::GuiEventDirectorSettings* lpSettingsEvent =
                        reinterpret_cast<const BrnGui::GuiEventDirectorSettings*>(lpEvent);
                    lpDirectorInputBuffer->SetDirectorProfileData(&lpSettingsEvent->mDirectorProfileData);
                    break;
                }

                case 476:
                    lpDirectorInputBuffer->SetStartNewProfileIntro();
                    break;

                case 477:
                    lpDirectorInputBuffer->SetStartGameIntroFlyby();
                    break;

                case 478:
                    lpDirectorInputBuffer->SetStopGameIntroFlyby();
                    break;

                case 415:
                    lpDirectorInputBuffer->SetCarSelectionChangedThisFrame();
                    break;

                // ARTIST 0x823CC6EC runs on into the calibration arm (so does the PS3 build); there is no break.
                case 303:
                {
                    const BrnGui::GuiEventPostEventRankUpSequenceStart* lpRankUpSequence =
                        reinterpret_cast<const BrnGui::GuiEventPostEventRankUpSequenceStart*>(lpEvent);
                    lpDirectorInputBuffer->SetRankUpThisFrame(true);
                    lpDirectorInputBuffer->SetRankUpNewRank(lpRankUpSequence->miPlayerNewRank);
                }

                case 514:
                    lpDirectorInputBuffer->SetGotColourCalibrationShownEvent();
                    break;

                case 515:
                    lpDirectorInputBuffer->SetGotColourCalibrationHiddenEvent();
                    break;

                case 94:
                {
                    const BrnGui::GuiEventFriendListShowing* lpFriendsListShowingEvent =
                        reinterpret_cast<const BrnGui::GuiEventFriendListShowing*>(lpEvent);
                    lpDirectorInputBuffer->SetShortcutMenuEvent(lpFriendsListShowingEvent->mbNowShowing);
                    break;
                }

                case 290:
                    lpDirectorInputBuffer->SetEnteredOnlinePostEvent();
                    break;

                case 77:
                    lpDirectorInputBuffer->SetCarSelectTickerClosedThisFrame();
                    break;

                case 294:
                    lpDirectorInputBuffer->SetLeftOnlinePostEvent();
                    break;

                case 480:
                    lpDirectorInputBuffer->SetFinishedOnlineEventLoading();
                    break;

                case 479:
                    lpDirectorInputBuffer->SetStartedOnlineEventLoading();
                    break;

                case 469:
                {
                    const BrnGui::GuiEvent100PerCentComplete* lpGuiEvent100Percent =
                        reinterpret_cast<const BrnGui::GuiEvent100PerCentComplete*>(lpEvent);
                    if (lpGuiEvent100Percent->mbEntered)
                    {
                        lpDirectorInputBuffer->SetStarting100PercentSequence();
                    }
                    else
                    {
                        lpDirectorInputBuffer->SetFinished100PercentSequence();
                    }
                    break;
                }

                // The carbon car sequence plays as the 100% one. Its arm is a copy: ARTIST splits the switch at 470 with 469
                // still in the lower table (0x823CBFDC, 0x823CC3F4), so the two ids were not one label list.
                case 470:
                {
                    const BrnGui::GuiEventCarbonCarSequence* lpCarbonCarSequence =
                        reinterpret_cast<const BrnGui::GuiEventCarbonCarSequence*>(lpEvent);
                    if (lpCarbonCarSequence->mbEntered)
                    {
                        lpDirectorInputBuffer->SetStarting100PercentSequence();
                    }
                    else
                    {
                        lpDirectorInputBuffer->SetFinished100PercentSequence();
                    }
                    break;
                }

                case 591:
                {
                    const BrnGui::GuiEventSetCameraTypeWire* lpSetCameraTypeEvent =
                        reinterpret_cast<const BrnGui::GuiEventSetCameraTypeWire*>(lpEvent);
                    switch (lpSetCameraTypeEvent->miCameraType)
                    {
                        case 0:
                            lpDirectorInputBuffer->SetCameraType(0);
                            break;
                        case 1:
                            lpDirectorInputBuffer->SetCameraType(1);
                            break;
                        default:
                            CGS_FAIL_STREAM_AT("Unhandled camera type : " << lpSetCameraTypeEvent->miCameraType << "\n", CGS_ARTIST_FILE, 1657);
                            break;
                    }
                    break;
                }

                default:
                    break;
            }

            liEventType = lpGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // @ 0x823CCA00 -- forward replay-bound GUI events to the replay module's post-sim GUI
    // event queue (ids 349 / 525..533 / 594), and register the case-595 serialiser with the
    // replay request interface.
    void BrnGameModule::BridgeGuiToReplay_PostSim(
        BrnReplays::ReplayIO::InputBuffer_PostSim* lpReplayModuleInputBuffer,
        const CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutputBuffer)
    {
        CGS_ASSERT_AT(lpReplayModuleInputBuffer != 0 && lpGuiOutputBuffer != 0,
                   "lpReplayModuleInputBuffer && lpGuiOutputBuffer", CGS_ARTIST_FILE, 1721);

        const CgsModule::VariableEventQueue<18432, 16>* lpGuiEventQueue = lpGuiOutputBuffer->GetOutEventQueue();
        CGS_ASSERT_AT(lpGuiEventQueue != 0, "lpGuiEventQueue", CGS_ARTIST_FILE, 1726);

        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventType = lpGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventType)
            {
                case 349: case 525: case 526: case 527: case 528: case 529:
                case 530: case 531: case 532: case 533: case 594:
                    lpReplayModuleInputBuffer->GetGuiEventQueue()->AddEvent(lpEvent, liEventType, liEventSize);
                    break;

                case 595:   // register the event's serialiser
                    lpReplayModuleInputBuffer->GetRequestInterface()->RegisterSerialiser(
                        static_cast<const BrnGui::GuiReplayRegisterSerialiser*>(lpEvent)->mpSerialiser);
                    break;

                default:
                    break;
            }

            liEventType = lpGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // ARTIST 0x823DEEB8 (DWARF GameBridgeGUIToX.cpp:870): translate each network-bound GUI event into its network event.
    void BrnGameModule::TranslateGuiEventsToNetworkEvents(
        BrnNetwork::BrnNetworkModuleIO::NetworkEventQueue* lpNetworkInputEventQueue,
        const CgsModule::VariableEventQueue<18432, 16>* lpGuiEventQueue)
    {
        using namespace BrnNetwork::BrnNetworkModuleIO;

        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId = lpGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);

        while (lpEvent != 0)
        {
            switch (liEventId)
            {
                case 270:
                {
                    NetworkInReqPostEventScalpsEvent lReqPostEventScalps;
                    lpNetworkInputEventQueue->AddEvent(lReqPostEventScalps);
                    break;
                }

                case 97:
                {
                    NetworkInBuddyCountRequest lReqBuddyCount;
                    lpNetworkInputEventQueue->AddEvent(lReqBuddyCount);
                    break;
                }

                case 98:
                {
                    NetworkInGetBuddies lNetworkGetBuddies;
                    lpNetworkInputEventQueue->AddEvent(lNetworkGetBuddies);
                    break;
                }

                case 99:
                {
                    const BrnGui::GuiEventOnlineShowProfile* lpGuiProfileEvent = static_cast<const BrnGui::GuiEventOnlineShowProfile*>(lpEvent);
                    CGS_ASSERT_AT(lpGuiProfileEvent != 0, "lpGuiProfileEvent", CGS_ARTIST_FILE, 949);
                    NetworkInShowProfile lShowProfileEvent;
                    lShowProfileEvent.mBuddyToShowProfile = lpGuiProfileEvent->mFriendToView;
                    lpNetworkInputEventQueue->AddEvent(lShowProfileEvent);
                    break;
                }

                case 100:
                {
                    const BrnGui::GuiEventOnlineInviteEvent* lGuiInviteEvent = static_cast<const BrnGui::GuiEventOnlineInviteEvent*>(lpEvent);
                    switch (lGuiInviteEvent->meRequestedAction)
                    {
                        case BrnGui::GuiEventOnlineInviteEvent::E_INVITEACTION_SEND:
                        {
                            NetworkInSendInvite lNtWorkSendInvite;
                            lNtWorkSendInvite.mBuddyToSendTo = lGuiInviteEvent->mFriendToAddress;
                            lpNetworkInputEventQueue->AddEvent(lNtWorkSendInvite);
                            break;
                        }

                        case BrnGui::GuiEventOnlineInviteEvent::E_INVITEACTION_REVOKE:
                        {
                            NetworkInRevokeInvite lNtWorkRevokeInvite;
                            lNtWorkRevokeInvite.mBuddyToRevokeInviteTo = lGuiInviteEvent->mFriendToAddress;
                            lNtWorkRevokeInvite.mbHasOnlineGameBeenStarted = lGuiInviteEvent->mbHasOnlineGameBeenStarted;
                            lpNetworkInputEventQueue->AddEvent(lNtWorkRevokeInvite);
                            break;
                        }

                        case BrnGui::GuiEventOnlineInviteEvent::E_INVITEACTION_ACCEPT:
                        {
                            NetworkInAcceptInvite lNtWorkAcceptInvite;
                            lNtWorkAcceptInvite.mBuddyName = lGuiInviteEvent->mFriendToAddress;
                            lpNetworkInputEventQueue->AddEvent(lNtWorkAcceptInvite);
                            break;
                        }

                        case BrnGui::GuiEventOnlineInviteEvent::E_INVITEACTION_DECLINE:
                        {
                            NetworkInDeclineInvite lNtWorkDeclineInvite;
                            lNtWorkDeclineInvite.mBuddyToDecline = lGuiInviteEvent->mFriendToAddress;
                            lpNetworkInputEventQueue->AddEvent(lNtWorkDeclineInvite);
                            break;
                        }

                        case BrnGui::GuiEventOnlineInviteEvent::E_INVITEACTION_JOIN:
                        {
                            NetworkInJoinBuddy lNtWorkJoinBuddy;
                            lNtWorkJoinBuddy.mBuddyToJoin = lGuiInviteEvent->mFriendToAddress;
                            lpNetworkInputEventQueue->AddEvent(lNtWorkJoinBuddy);
                            break;
                        }

                        case BrnGui::GuiEventOnlineInviteEvent::E_INVITEACTION_SIGN_IN:
                        {
                            NetworkInSendInvite lNtWorkSendInvite;
                            lNtWorkSendInvite.mBuddyToSendTo.Construct("");
                            lpNetworkInputEventQueue->AddEvent(lNtWorkSendInvite);
                            break;
                        }

                        case BrnGui::GuiEventOnlineInviteEvent::E_INVITEACTION_INSTANT_FREEBURN:
                        {
                            NetworkInInstantFreeburn lNtWorkInstantFreeburn;
                            lpNetworkInputEventQueue->AddEvent(lNtWorkInstantFreeburn);
                            break;
                        }

                        default:
                            CGS_FAIL_STREAM_AT("Invalid invite action : " << lGuiInviteEvent->meRequestedAction << "\n", CGS_ARTIST_FILE, 1020);
                            break;
                    }
                    break;
                }

                case 323:
                {
                    NetworkInTelemetryEvent lNetworkIn;
                    const BrnGui::GuiTelemetryEvent* lpTelemetryEvent = static_cast<const BrnGui::GuiTelemetryEvent*>(lpEvent);
                    lNetworkIn.mEventData = lpTelemetryEvent->mEventData;
                    lpNetworkInputEventQueue->AddEvent(lNetworkIn);
                    break;
                }

                case 474:
                {
                    NetworkInVoipEvent lNetworkIn;
                    const BrnGui::GuiEventVoipSettings* lpVoipSettingsEvent = static_cast<const BrnGui::GuiEventVoipSettings*>(lpEvent);
                    lNetworkIn.miVoipVolume = lpVoipSettingsEvent->miVoipVolume;
                    lpNetworkInputEventQueue->AddEvent(lNetworkIn);
                    break;
                }

                case 278:
                {
                    NetworkInSettingsUpdateEvent lNetworkIn;
                    const BrnGui::GuiEventNetworkSettingsUpdate* lpNetworkUpdate = static_cast<const BrnGui::GuiEventNetworkSettingsUpdate*>(lpEvent);
                    lNetworkIn.meCameraFeedSetting = static_cast<ECameraUserOptions>(lpNetworkUpdate->meCameraFeedSetting);
                    lpNetworkInputEventQueue->AddEvent(lNetworkIn);
                    break;
                }

                case 281:
                {
                    NetworkInLoadingScreenShown lNetworkIn;
                    lpNetworkInputEventQueue->AddEvent(lNetworkIn);
                    break;
                }

                case 353:
                {
                    NetworkInLiveRevengeProfileLoaded lNetworkIn;
                    const BrnGui::GuiEventLiveRevengeProfileData* lpLoadedEvent = reinterpret_cast<const BrnGui::GuiEventLiveRevengeProfileData*>(lpEvent);
                    lNetworkIn.mpLiveRevengeProfile = lpLoadedEvent->mpLiveRevengeProfile;
                    lpNetworkInputEventQueue->AddEvent(lNetworkIn);
                    break;
                }

                case 110:
                {
                    NetworkInSelectScoreboardEvent lScoreboardEvent;
                    lScoreboardEvent.Prepare();
                    lScoreboardEvent.GetCategories();
                    lpNetworkInputEventQueue->AddEvent(lScoreboardEvent);
                    break;
                }

                case 111:
                {
                    const BrnGui::GuiEventScoreboardRequestIndexEvent* lpRequestEvent = static_cast<const BrnGui::GuiEventScoreboardRequestIndexEvent*>(lpEvent);
                    NetworkInSelectScoreboardEvent lScoreboardEvent;
                    lScoreboardEvent.Prepare();
                    lScoreboardEvent.GetIndexes(lpRequestEvent->miCategory);
                    lpNetworkInputEventQueue->AddEvent(lScoreboardEvent);
                    break;
                }

                case 112:
                {
                    const BrnGui::GuiEventScoreboardRequestVariationEvent* lpRequestEvent = static_cast<const BrnGui::GuiEventScoreboardRequestVariationEvent*>(lpEvent);
                    NetworkInSelectScoreboardEvent lScoreboardEvent;
                    lScoreboardEvent.Prepare();
                    lScoreboardEvent.GetVariations(lpRequestEvent->miIndex);
                    lpNetworkInputEventQueue->AddEvent(lScoreboardEvent);
                    break;
                }

                case 113:
                {
                    const BrnGui::GuiEventScoreboardRequestTableEvent* lpRequestEvent = static_cast<const BrnGui::GuiEventScoreboardRequestTableEvent*>(lpEvent);
                    NetworkInSelectScoreboardEvent lScoreboardEvent;
                    lScoreboardEvent.Prepare();
                    lScoreboardEvent.GetScoreboard(lpRequestEvent->miVariation);
                    lpNetworkInputEventQueue->AddEvent(lScoreboardEvent);
                    break;
                }

                case 114:
                {
                    NetworkInSelectScoreboardEvent lScoreboardEvent;
                    lScoreboardEvent.Prepare();
                    lScoreboardEvent.PageUp();
                    lpNetworkInputEventQueue->AddEvent(lScoreboardEvent);
                    break;
                }

                case 115:
                {
                    NetworkInSelectScoreboardEvent lScoreboardEvent;
                    lScoreboardEvent.Prepare();
                    lScoreboardEvent.PageDown();
                    lpNetworkInputEventQueue->AddEvent(lScoreboardEvent);
                    break;
                }

                case 120:
                {
                    NetworkInShowGamerCard lShowGamerCardEvent;
                    const BrnGui::GuiEventScoreboardRequestGamercardEvent* lpGuiGamercardEvent = static_cast<const BrnGui::GuiEventScoreboardRequestGamercardEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpGuiGamercardEvent != 0, "lpGuiGamercardEvent", CGS_ARTIST_FILE, 1154);
                    lShowGamerCardEvent.mPlayerName = lpGuiGamercardEvent->mPlayerName;
                    lpNetworkInputEventQueue->AddEvent(lShowGamerCardEvent);
                    break;
                }

                case 121:
                {
                    NetworkInScoreTargetEvent lScoreTargetEvent;
                    const BrnGui::GuiEventScoreboardRequestEvScoreTarget* lpGuiReqScoreTargetEvent = static_cast<const BrnGui::GuiEventScoreboardRequestEvScoreTarget*>(lpEvent);
                    CGS_ASSERT_AT(lpGuiReqScoreTargetEvent != 0, "lpGuiReqScoreTargetEvent", CGS_ARTIST_FILE, 1169);
                    lScoreTargetEvent.mPlayerName = lpGuiReqScoreTargetEvent->mPlayerName;
                    lScoreTargetEvent.miScore = lpGuiReqScoreTargetEvent->miScore;
                    lScoreTargetEvent.miCategory = lpGuiReqScoreTargetEvent->miCategory;
                    lScoreTargetEvent.miIndex = lpGuiReqScoreTargetEvent->miIndex;
                    lScoreTargetEvent.miVariation = lpGuiReqScoreTargetEvent->miVariation;
                    lScoreTargetEvent.mbIsCurrentTarget = lpGuiReqScoreTargetEvent->mbIsCurrentTarget;
                    lpNetworkInputEventQueue->AddEvent(lScoreTargetEvent);
                    break;
                }

                case 124:
                {
                    NetworkInRequestAccountSettings lRequestAccountSettings;
                    lpNetworkInputEventQueue->AddEvent(lRequestAccountSettings);
                    break;
                }

                case 126:
                {
                    const BrnGui::GuiEventOnlineAccountUpdate* lpAccountUpdateEvent = static_cast<const BrnGui::GuiEventOnlineAccountUpdate*>(lpEvent);
                    NetworkInAccountUpdate lAccountUpdate;
                    lAccountUpdate.mbAgreeToShareInfoEA = lpAccountUpdateEvent->mbAgreeToShareInfoEA;
                    lAccountUpdate.mbAgreeToShareInfoPartners = lpAccountUpdateEvent->mbAgreeToShareInfoPartners;
                    lAccountUpdate.mbTelemetryEnable = lpAccountUpdateEvent->mbTelemetryEnable;
                    lpNetworkInputEventQueue->AddEvent(lAccountUpdate);
                    break;
                }

                case 568:
                {
                    NetworkInReqCamPicEvent lReqCamPicEvent;
                    const BrnGui::GuiEventRequestCompressedCamPic* lpReqCompCamPicEvent = static_cast<const BrnGui::GuiEventRequestCompressedCamPic*>(lpEvent);
                    CGS_ASSERT_AT(lpReqCompCamPicEvent != 0, "lpReqCompCamPicEvent", CGS_ARTIST_FILE, 1218);
                    lReqCamPicEvent.miQualitySetting = lpReqCompCamPicEvent->miQualitySetting;
                    lReqCamPicEvent.meCompressedFormat = lpReqCompCamPicEvent->meCompressedFormat;
                    lReqCamPicEvent.mpTextureToCompressedInto = lpReqCompCamPicEvent->mpTextureToCompressedInto;
                    lpNetworkInputEventQueue->AddEvent(lReqCamPicEvent);
                    break;
                }

                case 293:
                {
                    NetworkInLeftPostEvent lLeftPostEvent;
                    lpNetworkInputEventQueue->AddEvent(lLeftPostEvent);
                    break;
                }

                case 49:
                {
                    NetworkInCancelLogin lNetworkIn;
                    lpNetworkInputEventQueue->AddEvent(lNetworkIn);
                    break;
                }

                case 286:
                {
                    const BrnGui::GuiNetworkCustomRouteCreated* lpRouteCreatedEvent = static_cast<const BrnGui::GuiNetworkCustomRouteCreated*>(lpEvent);
                    NetworkInTelemetryEvent lTelemetryEvent;
                    lTelemetryEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_CUSTOM_ROUTE_CREATED);
                    lTelemetryEvent.mEventData.AddParameter(lpRouteCreatedEvent->miRoundNumber);
                    lTelemetryEvent.mEventData.AddParameter(lpRouteCreatedEvent->miNumberCheckpoints);
                    lpNetworkInputEventQueue->AddEvent(lTelemetryEvent);
                    break;
                }

                case 94:
                {
                    const BrnGui::GuiEventFriendListShowing* lpFriendListEvent = static_cast<const BrnGui::GuiEventFriendListShowing*>(lpEvent);
                    if (lpFriendListEvent->mbNowShowing)
                    {
                        NetworkInTelemetryEvent lTelemetry;
                        lTelemetry.mEventData.Construct(BrnNetwork::E_TELEMETRY_EASY_DRIVE_OPENED);
                        lpNetworkInputEventQueue->AddEvent(lTelemetry);
                    }
                    break;
                }

                case 287:
                {
                    NetworkInFriendsUtilShut lUtilShutEvent;
                    lpNetworkInputEventQueue->AddEvent(lUtilShutEvent);
                    break;
                }

                case 80:
                {
                    NetworkInLeavingJunkyard lEvent;
                    lpNetworkInputEventQueue->AddEvent(lEvent);
                    break;
                }

                default:
                    break;
            }

            liEventId = lpGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // DWARF GameBridgeGUIToX.cpp:847.
    void BrnGameModule::BridgeGuiToNetwork(BrnNetwork::BrnNetworkModuleIO::PostSimulationInputBuffer* lpNetworkInput,
                                           const CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutput)
    {
        lpNetworkInput->GetGuiEventQueue()->AppendGuiQueue(*lpGuiOutput->GetOutEventQueue());
        TranslateGuiEventsToNetworkEvents(lpNetworkInput->GetNetworkEventQueue(), lpGuiOutput->GetOutEventQueue());
    }
}

// FOLDED FROM GameBridgeGUIToX_GameState.cpp
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameSource/Game/GameBridgeGUIToX.h"
#include "GameSource/GameState/BrnGameStateModuleIO.h" // typed PostWorldInputBuffer owner
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsID.h"                        // CgsIDCompress ("GMInvAccept" / "GMStrOffline")
#include "GameShared/GameClasses/Development/CgsStrStream.h"          // CgsDev::StrStream (the formatted default-case assert)
#include "GameSource/GameState/Progression/BrnProfile.h"
#include "GameSource/GameState/TrainingManager/BrnTrainingManager.h"  // BrnGameState::TrainingManager (cases 94 / 473)
#include "SharedClasses/Progression/BrnTrainingTypes.h"               // BrnProgression::ETrainingType

#include <cstring>   // std::memcpy (models the Xbox XMemCpy block-copies)

#include "GameSource/Gui/SatNav/BrnGuiTracker.h"                       // GuiEventSetTracker
#include "GameSource/GameState/ImageManager/BrnGameStateImageManagerBase.h"   // the image gallery events
#include "SharedClasses/World/BrnCollisionTag.h"                      // BrnWorld::KI_INVALID_SECTION_INDEX

namespace BrnGame
{
    // ARTIST 0x823DDB78 (DWARF GameBridgeGUIToX.cpp:48): drain the GUI's out-event queue and post the matching game events. GUI 191 is
    // the one source of game event 93, which pauses and unpauses the simulation for the crash nav.
    void BrnGameModule::BridgeGuiToGameState(
        BrnGameState::GameStateModuleIO::PostWorldInputBuffer* lpGameStateInput,
        const CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutput)
    {
        using namespace BrnGameState::GameStateModuleIO;

        const CgsModule::VariableEventQueue<18432, 16>* lpGuiEventQueue = lpGuiOutput->GetOutEventQueue();
        GameEventQueue* lpGameEventQueue = lpGameStateInput->GetGameEventQueue();

        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventType = lpGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);

        while (lpEvent != 0)
        {
            switch (liEventType)
            {
                case 469:
                {
                    const BrnGui::GuiEvent100PerCentComplete* lpCompletionSequenceEvent = reinterpret_cast<const BrnGui::GuiEvent100PerCentComplete*>(lpEvent);
                    if (lpCompletionSequenceEvent->mbEntered == true)
                    {
                        GuiAwardSequenceStartEvent lEvent;
                        lpGameEventQueue->AddGameEvent(lEvent);
                    }
                    else
                    {
                        GuiAwardSequenceEndEvent lEvent;
                        lpGameEventQueue->AddGameEvent(lEvent);
                    }
                    break;
                }

                case 470:
                {
                    const BrnGui::GuiEventCarbonCarSequence* lpCarbonSequenceEvent = static_cast<const BrnGui::GuiEventCarbonCarSequence*>(lpEvent);
                    if (lpCarbonSequenceEvent->mbEntered == true)
                    {
                        GuiAwardSequenceStartEvent lEvent;
                        lpGameEventQueue->AddGameEvent(lEvent);
                    }
                    else
                    {
                        GuiAwardSequenceEndEvent lEvent;
                        lpGameEventQueue->AddGameEvent(lEvent);
                    }
                    break;
                }

                case 86:
                case 87:
                {
                    ResetProfileRequestEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 167:
                {
                    const BrnGui::GuiEventAcceptEventStart* lpEventStartInfo = reinterpret_cast<const BrnGui::GuiEventAcceptEventStart*>(lpEvent);
                    PlayerAcceptedModeEvent lAcceptModeEvent;
                    lAcceptModeEvent.mRaceId = lpEventStartInfo->mId;
                    memcpy(lAcceptModeEvent.mauLandmarkSectionIds, lpEventStartInfo->mauAiSectionIndices, sizeof(lAcceptModeEvent.mauLandmarkSectionIds));
                    memcpy(lAcceptModeEvent.maLandmarkIndices, lpEventStartInfo->maLandmarkIndices, sizeof(lAcceptModeEvent.maLandmarkIndices));
                    lAcceptModeEvent.meModeType = E_MODE_OFFLINE_RACE;
                    lAcceptModeEvent.muNumLandmarks = lpEventStartInfo->muNumLandmarks;
                    lpGameEventQueue->AddGameEvent(lAcceptModeEvent);
                    break;
                }

                case 161:
                {
                    FinishedMapPanEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 163:
                {
                    GuiFinishedOfflinePreEventEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 295:
                {
                    RivalShutDownDisplayFinshedEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 292:
                {
                    PostEventLeaveEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 146:
                {
                    PlayerExitedModeEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 324:
                {
                    OnlineCaptureWinnerPhotoFinishEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 65:
                {
                    const BrnGui::GuiRequestCarControlChangeEvent* lpChangeEvent = static_cast<const BrnGui::GuiRequestCarControlChangeEvent*>(lpEvent);
                    CarControlChangeRequestEvent lEvent;
                    lEvent.mbPlayerShouldHaveControl = lpChangeEvent->mbPlayerShouldHaveControl;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 352:
                {
                    const BrnGui::GuiEventProgressionProfileLoaded* lpLoadedEvent = static_cast<const BrnGui::GuiEventProgressionProfileLoaded*>(lpEvent);
                    ProgressionProfileLoadedEvent lProgressionLoadedEvent;
                    lProgressionLoadedEvent.mpProgressionProfile = lpLoadedEvent->mpProgressionProfile;
                    lpGameEventQueue->AddGameEvent(lProgressionLoadedEvent);
                    break;
                }

                case 354:
                {
                    ResetProfileRequestEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 191:
                {
                    const BrnGui::GuiEventActivateCrashNav* lpActivateCrashNav = static_cast<const BrnGui::GuiEventActivateCrashNav*>(lpEvent);
                    if (static_cast<s32>(lpActivateCrashNav->muActivate) == 0 && static_cast<s32>(lpActivateCrashNav->muParam) == 1)
                    {
                        PlayerEntersRaceMap lEvent;
                        lpGameEventQueue->AddGameEvent(lEvent);
                    }
                    CrashNavStateChangedEvent lCrashNavEvent;
                    lCrashNavEvent.mbActivated = (static_cast<s32>(lpActivateCrashNav->muActivate) == 0);
                    lpGameEventQueue->AddGameEvent(lCrashNavEvent);
                    break;
                }

                case 94:
                {
                    const BrnGui::GuiEventFriendListShowing* lpShowingEvent = static_cast<const BrnGui::GuiEventFriendListShowing*>(lpEvent);
                    RoadRuleInteractionChangeEvent lToggleRRInteractionEvent;
                    lToggleRRInteractionEvent.mbSwitchRoadRulesEnabled = !lpShowingEvent->mbNowShowing;
                    if (lpShowingEvent->mbNowShowing &&
                        !mGameStateModule.GetProgressionManager()->GetProfile()->HasPlayerSeenTrainingType(BrnProgression::E_TRAINING_TYPE_INTRO_TO_ONLINE_1))
                    {
                        mGameStateModule.GetTrainingManager()->RequestTraining(BrnProgression::E_TRAINING_TYPE_ACTIVATED_EASY_DRIVE);
                    }
                    lpGameEventQueue->AddGameEvent(lToggleRRInteractionEvent);
                    break;
                }

                case 192:
                {
                    const BrnGui::GuiEventActivateCarSelect* lpActivateCarSelect = static_cast<const BrnGui::GuiEventActivateCarSelect*>(lpEvent);
                    CarSelectStateChangedEvent lCarSelectEvent;
                    lCarSelectEvent.meCarSelectType = lpActivateCarSelect->meCarSelectType;
                    lCarSelectEvent.meState = lpActivateCarSelect->meState;
                    lpGameEventQueue->AddGameEvent(lCarSelectEvent);
                    break;
                }

                case 494:
                {
                    const BrnGui::CalculateRoute* lpCalculateRouteEvent = reinterpret_cast<const BrnGui::CalculateRoute*>(lpEvent);
                    LandmarkRouteRequestEvent lRouteRequest;
                    for (s32 liIndex = 0; liIndex < LandmarkRouteRequestEvent::KI_MAX_POINTS; ++liIndex)
                    {
                        lRouteRequest.maPositions[liIndex] = lpCalculateRouteEvent->maPositions[liIndex];
                        if (lpCalculateRouteEvent->mePointTypes[liIndex] == BrnGui::CalculateRoute::E_ROUTE_END_POINT_TYPE_LANDMARK)
                        {
                            lRouteRequest.mePointTypes[liIndex] = LandmarkRouteRequestEvent::E_ROUTE_END_POINT_TYPE_LANDMARK;
                        }
                        else if (lpCalculateRouteEvent->mePointTypes[liIndex] == BrnGui::CalculateRoute::E_ROUTE_END_POINT_TYPE_JUNCTION)
                        {
                            lRouteRequest.mePointTypes[liIndex] = LandmarkRouteRequestEvent::E_ROUTE_END_POINT_TYPE_JUNCTION;
                        }
                        else if (lpCalculateRouteEvent->mePointTypes[liIndex] == BrnGui::CalculateRoute::E_ROUTE_END_POINT_TYPE_PLAYERPOS)
                        {
                            lRouteRequest.mePointTypes[liIndex] = LandmarkRouteRequestEvent::E_ROUTE_END_POINT_TYPE_PLAYERPOS;
                        }
                        lRouteRequest.muJunctionIDs[liIndex] = lpCalculateRouteEvent->muJunctionIDs[liIndex];
                        lRouteRequest.maLandmarkIDs[liIndex] = lpCalculateRouteEvent->maLandmarkIDs[liIndex];
                        lRouteRequest.maSectionIndices[liIndex] = lpCalculateRouteEvent->maSectionIndices[liIndex];
                    }
                    lRouteRequest.mu16EventID = lpCalculateRouteEvent->mu16EventID;
                    lpGameEventQueue->AddGameEvent(lRouteRequest);
                    break;
                }

                case 193:
                {
                    const BrnGui::GuiEventRequestSpecificPreSetRaces* lpRequest = static_cast<const BrnGui::GuiEventRequestSpecificPreSetRaces*>(lpEvent);
                    RequestSpecificPreSetRaces lEvent;
                    lEvent.meRequiredGameMode = lpRequest->meRequiredGameMode;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 135:
                {
                    StreamingCompleteEvent lEvent;
                    lEvent.meModule = StreamingCompleteEvent::E_MODULE_GUI_SCREEN;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 405:
                {
                    PlayerInfoRequest lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 410:
                {
                    const BrnGui::GuiCarUnlockedLiveryRequest* lpRequest = static_cast<const BrnGui::GuiCarUnlockedLiveryRequest*>(lpEvent);
                    UnlockedLiveryRequest lEvent;
                    lEvent.mCgsID = lpRequest->mCgsID;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 77:
                {
                    CarUnlockTickerClosed lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 407:
                {
                    CarPersistentInfoRequestEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 408:
                {
                    CarVariableInfoRequestEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 409:
                {
                    const BrnGui::GuiCarSelectionRequest* lpCarSelection = static_cast<const BrnGui::GuiCarSelectionRequest*>(lpEvent);
                    CarSelectionRequestEvent lEvent;
                    lEvent.mbUnlocked = lpCarSelection->mbUnlocked;
                    lEvent.mbDummy = false;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 308:
                {
                    CheckGameCompleteEvent lIsGameCompleteEvent;
                    lpGameEventQueue->AddGameEvent(lIsGameCompleteEvent);
                    break;
                }

                case 78:
                {
                    const BrnGui::GuiRequestCarUnlockEvent* lpGuiRequestCarUnlockEvent = static_cast<const BrnGui::GuiRequestCarUnlockEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpGuiRequestCarUnlockEvent != 0, "lpGuiRequestCarUnlockEvent != NULL", CGS_ARTIST_FILE, 342);
                    RequestCarUnlockEvent lRequestCarUnlockEvent;
                    lRequestCarUnlockEvent.mCarModelId = lpGuiRequestCarUnlockEvent->mCarModelId;
                    lpGameEventQueue->AddGameEvent(lRequestCarUnlockEvent);
                    break;
                }

                case 415:
                {
                    const BrnGui::GuiChangeCarEvent* lpChangeCar = static_cast<const BrnGui::GuiChangeCarEvent*>(lpEvent);
                    SelectPlayerCarEvent lEvent;
                    lEvent.mCarModelId = lpChangeCar->mCarId;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 416:
                {
                    const BrnGui::GuiChangePlayerCarColourEvent* lpChangeColour = static_cast<const BrnGui::GuiChangePlayerCarColourEvent*>(lpEvent);
                    ChangePlayerCarColourEvent lEvent;
                    lEvent.muPaletteIndex = lpChangeColour->muPaletteIndex;
                    lEvent.muColourIndex = lpChangeColour->muColourIndex;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 411:
                {
                    const BrnGui::GuiPlayerCarColourRequest* lpCarColourRequest = static_cast<const BrnGui::GuiPlayerCarColourRequest*>(lpEvent);
                    PlayerCarColourRequestEvent lPlayerCarColourRequestEvent;
                    lPlayerCarColourRequestEvent.mCarId = lpCarColourRequest->mCarId;
                    lpGameEventQueue->AddGameEvent(lPlayerCarColourRequestEvent);
                    break;
                }

                case 232:
                {
                    const BrnGui::GuiEventSetTracker* lpSetTrackerEvent = reinterpret_cast<const BrnGui::GuiEventSetTracker*>(lpEvent);
                    RequestFreeRoamTrackerEvent lEvent;
                    lEvent.mTargetPosition = lpSetTrackerEvent->mTrackedDataInfo[0].mv3Position;
                    lEvent.muTargetSectionId = lpSetTrackerEvent->mTrackedDataInfo[0].muTargetSectionId;
                    CGS_ASSERT_AT(lEvent.muTargetSectionId != BrnWorld::KI_INVALID_SECTION_INDEX,
                                  "lEvent.muTargetSectionId != BrnWorld::KI_INVALID_SECTION_INDEX", CGS_ARTIST_FILE, 396);
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 172:
                {
                    const BrnGui::GuiEventCustomeEventCreate* lpCreateEvent = reinterpret_cast<const BrnGui::GuiEventCustomeEventCreate*>(lpEvent);
                    AddCustomRaceEvent lAddCustomEvent;
                    lAddCustomEvent.mRace = lpCreateEvent->mRace;
                    lpGameEventQueue->AddGameEvent(lAddCustomEvent);
                    break;
                }

                case 174:
                {
                    const BrnGui::GuiEventCustomeEventDelete* lpDeleteEvent = reinterpret_cast<const BrnGui::GuiEventCustomeEventDelete*>(lpEvent);
                    RemoveCustomRaceEvent lDeleteCustomEvent;
                    lDeleteCustomEvent.mRaceId = lpDeleteEvent->mRace.GetId();
                    lpGameEventQueue->AddGameEvent(lDeleteCustomEvent);
                    break;
                }

                case 197:
                {
                    const BrnGui::GuiEventRequestLandmarkRaceData* lpRequest = static_cast<const BrnGui::GuiEventRequestLandmarkRaceData*>(lpEvent);
                    LandmarkInfoRequestEvent lLandmarkInfoRequest;
                    lLandmarkInfoRequest.mLandmarkIndex = lpRequest->mLandmarkIndex;
                    lpGameEventQueue->AddGameEvent(lLandmarkInfoRequest);
                    break;
                }

                case 195:
                {
                    const BrnGui::GuiEventRequestDistrict* lpGuiRequest = static_cast<const BrnGui::GuiEventRequestDistrict*>(lpEvent);
                    RegionFromPositionRequestEvent lRequest;
                    lRequest.mPosition = lpGuiRequest->mv3WorldPos;
                    lpGameEventQueue->AddGameEvent(lRequest);
                    break;
                }

                case 268:
                {
                    PrepareForOnlineEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 269:
                {
                    const BrnGui::GuiEventNetworkSplashEvent* lpSplashEvent = reinterpret_cast<const BrnGui::GuiEventNetworkSplashEvent*>(lpEvent);
                    if (lpSplashEvent->meSplashState == BrnGui::GuiEventNetworkSplashEvent::E_SPLASH_STATE_FINISHED)
                    {
                        FinishedSplashEvent lEvent;
                        lpGameEventQueue->AddGameEvent(lEvent);
                    }
                    break;
                }

                case 282:
                {
                    MarkedManLoadedEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 189:
                {
                    const BrnGui::GuiOverlayCompleteEvent* lpCompleteEvent = static_cast<const BrnGui::GuiOverlayCompleteEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpCompleteEvent != 0, "lpCompleteEvent", CGS_ARTIST_FILE, 484);
                    if (lpCompleteEvent->mOverlayId == CgsIDCompress("GMInvAccept") &&
                        lpCompleteEvent->meLeaveMethod == BrnGui::GuiOverlayCompleteEvent::E_LEAVEMETHOD_OK)
                    {
                        PrepareForInviteEvent lEvent;
                        lpGameEventQueue->AddGameEvent(lEvent);
                    }
                    else if (lpCompleteEvent->mOverlayId == CgsIDCompress("GMStrOffline"))
                    {
                        StartOfflineGameModeEvent lStartOfflineGameModeEvent;
                        lStartOfflineGameModeEvent.mbConfirm = (lpCompleteEvent->meLeaveMethod == BrnGui::GuiOverlayCompleteEvent::E_LEAVEMETHOD_OK);
                        lpGameEventQueue->AddGameEvent(lStartOfflineGameModeEvent);
                    }
                    break;
                }

                case 326:
                {
                    const BrnGui::GuiEventRoadRuleModeRequest* lpRequest = static_cast<const BrnGui::GuiEventRoadRuleModeRequest*>(lpEvent);
                    GUISwitchRoadRuleStateEvent lRoadRuleStateEvent;
                    if (lpRequest->mbRoadRulesOn)
                    {
                        if (lpRequest->meNewMode == BrnStreetData::E_SCORE_TYPE_TIME)
                        {
                            lRoadRuleStateEvent.meRoadRuleState = GUISwitchRoadRuleStateEvent::E_ROAD_RULE_STATE_TIME;
                        }
                        else
                        {
                            lRoadRuleStateEvent.meRoadRuleState = GUISwitchRoadRuleStateEvent::E_ROAD_RULE_STATE_CRASH;
                        }
                    }
                    else
                    {
                        lRoadRuleStateEvent.meRoadRuleState = GUISwitchRoadRuleStateEvent::E_ROAD_RULE_STATE_OFF;
                    }
                    lpGameEventQueue->AddGameEvent(lRoadRuleStateEvent);
                    break;
                }

                case 330:
                {
                    const BrnGui::GuiEventSetRoadRuleScoreMode* lpScoreModeChange = reinterpret_cast<const BrnGui::GuiEventSetRoadRuleScoreMode*>(lpEvent);
                    RoadRuleModeSwitchEvent lRoadRuleModeSwitchEvent;
                    lRoadRuleModeSwitchEvent.mbIsOnline = false;
                    lpGameEventQueue->AddGameEvent(lRoadRuleModeSwitchEvent);
                    break;
                }

                case 327:
                {
                    const BrnGui::GuiEventRoadRuleDataRequest* lpRequest = reinterpret_cast<const BrnGui::GuiEventRoadRuleDataRequest*>(lpEvent);
                    RoadRulesDataRequestEvent lRoadRulesDataRequestEvent;
                    lRoadRulesDataRequestEvent.mRoadId = *reinterpret_cast<const CgsID*>(lpRequest->maData);
                    lpGameEventQueue->AddGameEvent(lRoadRulesDataRequestEvent);
                    break;
                }

                case 331:
                {
                    const BrnGui::GuiEventChallengedEventDataRequest* lpRequest = reinterpret_cast<const BrnGui::GuiEventChallengedEventDataRequest*>(lpEvent);
                    CGS_ASSERT_AT(lpRequest != 0, "lpRequest", CGS_ARTIST_FILE, 562);
                    EventDataRequestEvent lEvent;
                    lEvent.mEventId = *reinterpret_cast<const CgsID*>(lpRequest->maData);
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 435:
                {
                    GameStatsRequestEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 437:
                {
                    RankInfoRequestEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 441:
                {
                    RivalriesAllDataRequestEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 443:
                {
                    const BrnGui::GuiEventRivalInfoRequest* lpRivalryRequest = static_cast<const BrnGui::GuiEventRivalInfoRequest*>(lpEvent);
                    RivalriesOneDataRequestEvent lRivalInfoRequest;
                    lRivalInfoRequest.mRivalID = lpRivalryRequest->mRivalID;
                    lpGameEventQueue->AddGameEvent(lRivalInfoRequest);
                    break;
                }

                case 517:
                {
                    const BrnGui::GuiImageGalleryRequestEvent* lpGuiImageGalleryRequest = static_cast<const BrnGui::GuiImageGalleryRequestEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpGuiImageGalleryRequest != 0, "lpGuiImageGalleryRequest", CGS_ARTIST_FILE, 607);
                    BrnGameState::ImageGalleryRequestEvent lImageGalleryRequestEvent;
                    lImageGalleryRequestEvent.meImageGalleryRequest = lpGuiImageGalleryRequest->meImageGalleryRequest;
                    lImageGalleryRequestEvent.meImageGalleryImageType = lpGuiImageGalleryRequest->meImageGalleryImageType;
                    lImageGalleryRequestEvent.miImageIndex = lpGuiImageGalleryRequest->miImageIndex;
                    lImageGalleryRequestEvent.miSlotIndex = lpGuiImageGalleryRequest->miSlotIndex;
                    lpGameEventQueue->AddGameEvent(lImageGalleryRequestEvent);
                    break;
                }

                case 519:
                {
                    const BrnGui::GuiImageGalleryRequestCollectedCountEvent* lpGuiRequest = static_cast<const BrnGui::GuiImageGalleryRequestCollectedCountEvent*>(lpEvent);
                    BrnGameState::ImageGalleryCountRequestEvent lRequestEvent;
                    lRequestEvent.meImageGalleryImageType = lpGuiRequest->meImageGalleryImageType;
                    lpGameEventQueue->AddGameEvent(lRequestEvent);
                    break;
                }

                case 521:
                {
                    const BrnGui::GuiImageGalleryRequestCollectedDataEvent* lpGuiRequest = static_cast<const BrnGui::GuiImageGalleryRequestCollectedDataEvent*>(lpEvent);
                    BrnGameState::ImageGalleryDataRequestEvent lRequestEvent;
                    lRequestEvent.meImageGalleryImageType = lpGuiRequest->meImageGalleryImageType;
                    lpGameEventQueue->AddGameEvent(lRequestEvent);
                    break;
                }

                case 370:
                {
                    PaybackTriggerableEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 329:
                {
                    const BrnGui::GuiEventRoadRuleTickerScoreRequest* lpScoreRequestEvent = static_cast<const BrnGui::GuiEventRoadRuleTickerScoreRequest*>(lpEvent);
                    CGS_ASSERT_AT(lpScoreRequestEvent != 0, "lpScoreRequestEvent", CGS_ARTIST_FILE, 655);
                    RoadRulesScoreRequestEvent lRoadRulesScoreRequestEvent;
                    lRoadRulesScoreRequestEvent.mRoadChallengeIndex = lpScoreRequestEvent->mRoadChallengeIndex;
                    lpGameEventQueue->AddGameEvent(lRoadRulesScoreRequestEvent);
                    break;
                }

                case 357:
                {
                    const BrnGui::GuiEventAutosaveCompleted* lpAutosaveCompletedEvent = static_cast<const BrnGui::GuiEventAutosaveCompleted*>(lpEvent);
                    CGS_ASSERT_AT(lpAutosaveCompletedEvent != 0, "lpAutosaveCompletedEvent", CGS_ARTIST_FILE, 670);
                    if (lpAutosaveCompletedEvent->miNumberOfImageFiles > 0)
                    {
                        BrnGameState::ImageFilesSavedEvent lImageFileSavedEvent;
                        lImageFileSavedEvent.miNumSavedFiles = lpAutosaveCompletedEvent->miNumberOfImageFiles;
                        CgsCore::MemCpy(lImageFileSavedEvent.maSavedFileInfos, lpAutosaveCompletedEvent->mImageFileInfo,
                                        lpAutosaveCompletedEvent->miNumberOfImageFiles * sizeof(lpAutosaveCompletedEvent->mImageFileInfo));
                        lpGameEventQueue->AddGameEvent(lImageFileSavedEvent);
                    }
                    break;
                }

                case 360:
                {
                    const BrnGui::GuiEventImageFilesLoaded* lpImagesLoadedEvent = static_cast<const BrnGui::GuiEventImageFilesLoaded*>(lpEvent);
                    CGS_ASSERT_AT(lpImagesLoadedEvent != 0, "lpImagesLoadedEvent", CGS_ARTIST_FILE, 695);
                    BrnGameState::ImageFilesLoadedEvent lImagesLoadedEvent;
                    CgsCore::MemCpy(lImagesLoadedEvent.maFileInfos, lpImagesLoadedEvent->mImageFileInfo, sizeof(lImagesLoadedEvent.maFileInfos));
                    lpGameEventQueue->AddGameEvent(lImagesLoadedEvent);
                    break;
                }

                case 555:
                {
                    EventStateRequestEvent lEventStateRequestEvent;
                    lpGameEventQueue->AddGameEvent(lEventStateRequestEvent);
                    break;
                }

                case 145:
                {
                    GuiStartedGameEvent lGuiStartedGameEvent;
                    lpGameEventQueue->AddGameEvent(lGuiStartedGameEvent);
                    break;
                }

                case 573:
                {
                    const BrnGui::GuiChallengeSelectedEvent* lpChallengeSelectedEvent = reinterpret_cast<const BrnGui::GuiChallengeSelectedEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpChallengeSelectedEvent != 0, "lpChallengeSelectedEvent", CGS_ARTIST_FILE, 727);
                    FreeburnChallengeSelectedEvent lSelectedChallenge;
                    lSelectedChallenge.mChallengeID = lpChallengeSelectedEvent->mChallengeID;
                    lSelectedChallenge.meFreeburnChallengeStyle = lpChallengeSelectedEvent->meFreeburnChallengeStyle;
                    switch (lpChallengeSelectedEvent->meAction)
                    {
                        case BrnGui::GuiChallengeSelectedEvent::E_ACTION_CHOSEN:
                            lSelectedChallenge.meAction = FreeburnChallengeSelectedEvent::E_ACTION_CHOSEN;
                            break;
                        case BrnGui::GuiChallengeSelectedEvent::E_ACTION_SHOWN:
                            lSelectedChallenge.meAction = FreeburnChallengeSelectedEvent::E_ACTION_SHOWN;
                            break;
                        case BrnGui::GuiChallengeSelectedEvent::E_ACTION_HIDDEN:
                            lSelectedChallenge.meAction = FreeburnChallengeSelectedEvent::E_ACTION_HIDDEN;
                            break;
                        case BrnGui::GuiChallengeSelectedEvent::E_ACTION_CANCELED:
                            lSelectedChallenge.meAction = FreeburnChallengeSelectedEvent::E_ACTION_CANCELED;
                            break;
                        default:
                            CGS_FAIL_STREAM_AT("Unknown freeburn challenge selector action " << lpChallengeSelectedEvent->meAction, CGS_ARTIST_FILE, 756);
                            break;
                    }
                    lpGameEventQueue->AddGameEvent(lSelectedChallenge);
                    break;
                }

                case 580:
                {
                    FreeburnChallengeRequestEveryPlayerStatusEvent lRequestStatus;
                    lpGameEventQueue->AddGameEvent(lRequestStatus);
                    break;
                }

                case 92:
                {
                    LoadingScreenLoadedEvent lEvent;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                case 472:
                {
                    const BrnGui::GuiEventControllerSettings* lpControllerSettingsEvent = static_cast<const BrnGui::GuiEventControllerSettings*>(lpEvent);
                    ConfigControllerEvent lConfigController;
                    lConfigController.mbSixAxisShowtime = lpControllerSettingsEvent->mbSixAxisShowtime;
                    lConfigController.mbSixAxisSteering = lpControllerSettingsEvent->mbSixAxisSteering;
                    lConfigController.mbForceFeedback = lpControllerSettingsEvent->mbForceFeedback;
                    lpGameEventQueue->AddGameEvent(lConfigController);
                    break;
                }

                case 473:
                {
                    const BrnGui::GuiEventGameOptionsSettings* lpGameOptionsSettingsEvent = static_cast<const BrnGui::GuiEventGameOptionsSettings*>(lpEvent);
                    mGameStateModule.GetTrainingManager()->OnEnableTrainingTips(lpGameOptionsSettingsEvent->mbGameTips);
                    break;
                }

                case 328:
                {
                    RoadRulesBatchDataRequestEvent lRoadRulesBatchDataRequestEvent;
                    lpGameEventQueue->AddGameEvent(lRoadRulesBatchDataRequestEvent);
                    break;
                }

                case 572:
                {
                    const BrnGui::GuiEventRequestTraining* lpGuiEventRequestTraining = reinterpret_cast<const BrnGui::GuiEventRequestTraining*>(lpEvent);
                    RequestGameTrainingEvent lRequestTraining;
                    lRequestTraining.meTrainingType = lpGuiEventRequestTraining->meTrainingType;
                    lpGameEventQueue->AddGameEvent(lRequestTraining);
                    break;
                }

                case 293:
                {
                    LeftOnlinePostEventEvent lLeftPostEvent;
                    lpGameEventQueue->AddGameEvent(lLeftPostEvent);
                    break;
                }

                case 286:
                {
                    OnlineCreatedCustomRouteEvent lCustomRouteEvent;
                    lpGameEventQueue->AddGameEvent(lCustomRouteEvent);
                    break;
                }

                case 231:
                {
                    PlayerFinishedModeEvent lEvent;
                    lEvent.mbCarDestroyed = false;
                    lEvent.mbTimedOut = false;
                    lEvent.mbCrossedFinishLine = true;
                    lpGameEventQueue->AddGameEvent(lEvent);
                    break;
                }

                default:
                    break;
            }

            liEventType = lpGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }
}

// FOLDED FROM GameBridgeGUIToX_Sound.cpp
// ============================================================================
// b5-decomp/src/GameSource/Game/GameBridgeGUIToX_Sound.cpp
//
// SIBLING SPLIT of GameBridgeGUIToX.cpp (the established precedent: that parent
// TU cannot be mounted -- its two event-translating members reference six symbols
// with no home in the linked set, one of which, TelemetryData::AddParameter, has
// no reconstructed home anywhere; see the parent banner and the build bat's
// GameBridgeGUIToX_GameState.cpp note). BridgeGuiToSound gained its caller with
// the faithful-audio-engine phase C4 spine wiring (LoadingScriptedState::Update
// drives it each frame @0x823F2A2C), so it is MOVED -- not copied -- here so it
// can be mounted on its own. Folding it back later is a delete.
//
// Bodied here (1 ledger function):
//   BrnGame::BrnGameModule::BridgeGuiToSound @ 0x823C0A58  (DWARF home
//   GameSource/Game/GameBridgeGUIToX.cpp)
// ============================================================================

#include "GameSource/Game/BrnGameModule.hpp"
#include "GameSource/Game/GameBridgeGUIToX.h"                 // typed GetGuiOutEventQueue bridge
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"     // RootInputBuffer + GuiEventQueue

namespace BrnGame
{
    // @ 0x823C0A58 -- hand the GUI output buffer's out-event queue to the sound root input
    // buffer (SetGuiEventQueue) so the sound module can drain GUI events.
    void BrnGameModule::BridgeGuiToSound(
        BrnSound::Module::Io::RootInputBuffer* lpSoundModuleInputBuffer,
        const CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutputBuffer)
    {
        CGS_ASSERT_AT(lpSoundModuleInputBuffer != 0 && lpGuiOutputBuffer != 0,
                   "lpSoundModuleInputBuffer && lpGuiOutputBuffer", CGS_ARTIST_FILE, 1694);

        const CgsModule::VariableEventQueue<18432, 16>* lpGuiEventQueue =
            GetGuiOutEventQueue(lpGuiOutputBuffer);
        CGS_ASSERT_AT(lpGuiEventQueue != 0, "lpGuiEventQueue", CGS_ARTIST_FILE, 1699);
        lpSoundModuleInputBuffer->SetGuiEventQueue(
            reinterpret_cast<const BrnSound::Module::Io::RootInputBuffer::GuiEventQueue*>(
                lpGuiEventQueue));
    }
}

// FOLDED FROM GameBridgeGUIToX_wBT_01.cpp
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Gui/CgsGuiModuleIO.h"                    // CgsGuiModuleIO::OutputBuffer (out events + game actions)
#include "GameShared/GameClasses/Gui/Model/CgsModelModuleIO.h"            // CgsGui::ModelIO::OutputBuffer::GetGuiResourceRequestQueue
#include "GameShared/GameClasses/Module/CgsBaseEventReceiverQueue.h"      // EventReceiverQueue<256,16> -> BaseEventReceiverQueue
#include "GameSource/Resource/BrnGameDataModuleIO.h"                      // BrnResource::GameDataIO::InputBuffer
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h"         // RequestInterface<256>
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueueImpl.h"     // RequestInterface<N>::GetVehicleList / GetWheelList bodies
#include "GameSource/World/BrnWorldModuleIO.h"                            // BrnWorldIO::UpdateInputBuffer
#include "GameSource/World/EntityModules/WorldEntityModule/SharedIO/BrnWorldEntityRequestInterface.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // GuiEventNetworkVehicleListRequest / GuiCarSelectWheelRequest
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                     // GuiEventRequestCollisionWorldEvent

// GameBridgeGUIToX partfile (blocked-TU wave): the two GUI-output bridges that feed the
// GameData module and the world, beside their home GameBridgeGUIToX.cpp.

namespace BrnGame
{
    // GameBridgeGUIToX.cpp. Forward the GUI model's resource requests into the GameData
    // input, then translate the GUI's vehicle/wheel list requests into GameData list requests
    // built in a local RequestInterface<256> and appended in one block at the end.
    //   263 GuiEventNetworkVehicleListRequest -> GetVehicleList(id 0) + GetWheelList(id 1)
    //   417 GuiCarSelectWheelRequest          -> GetWheelList(id 1)
    // Both reply into the requesting screen's receiver queue.
    void BrnGameModule::BridgeGuiToResource(BrnResource::GameDataIO::InputBuffer* lpGDMInput,
                                            const CgsGui::ModelIO::OutputBuffer* lpModelOutput,
                                            const CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutput)
    {
        static const s32 KI_VEHICLE_LIST_EVENT_ID = 0;
        static const s32 KI_WHEEL_LIST_EVENT_ID   = 1;

        BrnResource::GameDataIO::RequestInterface<BrnResource::GameDataIO::InputBuffer::knRequestInterfaceQueueSize>* lpRequestInterface = lpGDMInput->GetRequestInterface();
        lpRequestInterface->mRequestQueue.Append(*lpModelOutput->GetGuiResourceRequestQueue());

        const CgsGui::CgsGuiModuleIO::OutputBuffer::GuiEventQueue* lpGuiEventQueue = lpGuiOutput->GetOutEventQueue();
        BrnResource::GameDataIO::RequestInterface<256> lRequestInterface;
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventType = lpGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        lRequestInterface.Construct();

        while (lpEvent != 0)
        {
            switch (liEventType)
            {
            case 263:
            {
                const BrnGui::GuiEventNetworkVehicleListRequest* lpRequest =
                    reinterpret_cast<const BrnGui::GuiEventNetworkVehicleListRequest*>(lpEvent);
                lRequestInterface.GetVehicleList(lpRequest->mpReceiverQueue, KI_VEHICLE_LIST_EVENT_ID);
                lRequestInterface.GetWheelList(lpRequest->mpReceiverQueue, KI_WHEEL_LIST_EVENT_ID);
                break;
            }
            case 417:
            {
                const BrnGui::GuiCarSelectWheelRequest* lpRequest =
                    reinterpret_cast<const BrnGui::GuiCarSelectWheelRequest*>(lpEvent);
                lRequestInterface.GetWheelList(lpRequest->mpReceiverQueue, KI_WHEEL_LIST_EVENT_ID);
                break;
            }
            }
            liEventType = lpGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        lpGDMInput->AppendRequestInterface(&lRequestInterface);
    }

    // GameBridgeGUIToX.cpp. Turn the GUI's collision-world requests (493) into the
    // world-entity request flags, then hand the GUI's game actions to the world input.
    // The request kind is compared unsigned: 0 invalidates, 1 validates, anything else
    // trips the (non-gating) assert.
    void BrnGameModule::BridgeGuiToWorld(BrnWorldIO::UpdateInputBuffer* lpWorldInput,
                                         const CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutputBuffer)
    {
        typedef BrnGui::GuiEventRequestCollisionWorldEvent CollisionWorldEvent;

        const CgsGui::CgsGuiModuleIO::OutputBuffer::GuiEventQueue* lpGuiEventQueue = lpGuiOutputBuffer->GetOutEventQueue();
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventType = lpGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);

        while (lpEvent != 0)
        {
            if (liEventType == 493)
            {
                const CollisionWorldEvent* lpCollisionWorldEvent = reinterpret_cast<const CollisionWorldEvent*>(lpEvent);
                // ARTIST 0x823CBEE4..0x823CBF24 lays the arms out default, validate, invalidate
                // (the assert block falls through first): a switch in that source order.
                switch (lpCollisionWorldEvent->meEventType)
                {
                default:
                    CGS_FAIL_AT("Invalid collsion world request event type", CGS_ARTIST_FILE, 1409);
                    break;
                case CollisionWorldEvent::E_COLLISON_WORLD_VALIDATE:
                    lpWorldInput->GetWorldEntityRequestInterface()->ValidateCollisionWorld();
                    break;
                case CollisionWorldEvent::E_COLLISON_WORLD_INVALIDATE:
                    lpWorldInput->GetWorldEntityRequestInterface()->InvalidateCollisionWorld();
                    break;
                }
            }
            liEventType = lpGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        lpWorldInput->GetGameActionQueue()->Append(*lpGuiOutputBuffer->GetGameActionQueue());
    }
}

#undef CGS_ARTIST_FILE
