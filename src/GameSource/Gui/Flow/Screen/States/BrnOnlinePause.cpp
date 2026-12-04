// BrnGui::OnlinePause -- the online pause screen state.
//
//   OnEnter / OnLeave / Update, and the three helpers Update reaches: the load sequencer
//   (CheckForCompletedLoads), the controller handler and the overlay-complete handler.
//   Out-queue records are posted through GetOutputEventQueue()->AddEvent with their wire
//   sizes, on channel 40 (GUI out) unless noted.

#include "GameSource/Gui/Flow/Screen/States/BrnOnlinePause.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlinePause.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsID.h"                            // CgsIDCompress
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"               // GuiEventControllerInputPressed
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // the state in-queue / AddEvent
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // GuiOverlayRequest, GuiEventActivateCrashNav, GuiFlow
#include "GameSource/Gui/BrnGuiShared.h"                                  // gGuiResourceIdentifier
#include "GameSource/Gui/SatNav/BrnGuiTracker.h"                          // GuiTracker::ClearTracker

namespace BrnGui
{
    const CgsGui::sResourceTuple OnlinePause::maResourceTuplesToLoad[] =
        { { 169, CgsGui::E_GUI_RESOURCETYPE_APT } };
    const s32 OnlinePause::miNumResourcesToLoad = 1;

    // The events the screen subscribes to, in the console's order: round finished, controller
    // action, gui cache, leave game, overlay complete, network disconnected.
    const s32 OnlinePause::maiEventToObserve[6] = { 320, 6, 64, 322, 189, 44 };
    const s32 OnlinePause::miNumEventsObserved  = 6;

    const char OnlinePause::KAC_PAUSE_OPTIONS_COMPONENT[7] = "Option";

    // The menu rows, top to bottom (indexed by the highlighted row).
    const char* OnlinePause::KAPC_PAUSE_OPTION_STRING_IDS[OnlinePause::KI_NUM_COMPONENTS_TO_LOAD] =
    {
        "$ONLINE_PAUSE_OPTION_CONTINUE",
        "$ONLINE_PAUSE_OPTION_QUIT",
        "DEBUG Finish Round",
    };

    namespace
    {
        typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;   // mpInGuiEventQueue's real type

        const s32 KI_CHANNEL_GUI_OUT      = 40;
        const s32 KI_CHANNEL_GUI_INTERNAL = 42;

        // The in-queue events Update dispatches on (the maiEventToObserve set).
        const s32 KI_EVENT_CONTROLLER_INPUT     = 6;
        const s32 KI_EVENT_NETWORK_DISCONNECTED = 44;
        const s32 KI_EVENT_GUI_CACHE            = 64;
        const s32 KI_EVENT_OVERLAY_COMPLETE     = 189;
        const s32 KI_EVENT_ROUND_FINISHED       = 320;
        const s32 KI_EVENT_LEAVE_GAME           = 322;

        // The controller actions HandleControllerInput reacts to (payload word +4 of event 6).
        const s32 KI_ACTION_MENU_UP   = 41;
        const s32 KI_ACTION_MENU_DOWN = 42;
        const s32 KI_ACTION_BACK      = 45;
        const s32 KI_ACTION_SELECT    = 49;
        const s32 KI_ACTION_BACK_ALT  = 50;

        // The menu rows (KAPC_PAUSE_OPTION_STRING_IDS order).
        const s32 KI_OPTION_CONTINUE     = 0;
        const s32 KI_OPTION_QUIT         = 1;
        const s32 KI_OPTION_FINISH_ROUND = 2;

        // The out-queue ids: car control on/off, show/hide HUD, the leave-game-confirmed
        // request and the front-end-screen-closed record.
        const s32 KI_GUI_EVENT_CAR_CONTROL_CHANGE = 65;
        const s32 KI_GUI_EVENT_SHOW_HIDE_HUD      = 148;
        const s32 KI_GUI_EVENT_LEAVE_GAME         = 250;
        const s32 KI_GUI_EVENT_SCREEN_CLOSED      = 533;

        // FLAG: the X360-only screen-closed record (id 533): no DWARF type, empty payload.
        struct GuiEventScreenClosed : public CgsGui::GuiEvent<KI_GUI_EVENT_SCREEN_CLOSED>
        {
        };

        // The screen's apt movie is its own resource NAME (gGuiResourceIdentifier[169] ==
        // "ON_PAUSE", the same id as maResourceTuplesToLoad[0]); level 3. OnLeave unbinds the
        // level with the empty name.
        const s32         KI_RESOURCE_ID_ONLINE_PAUSE = 169;
        const s32         KI_APT_MOVIE_LEVEL          = 3;
        const char* const KPC_NO_MOVIE_NAME           = "";

        // The menu component's apt id argument (no parent, unset id).
        const u64 KU_NO_APT_ID = 0xFFFFFFFFull;
    }

    // Subscribe, start loading the screen, hide the HUD (internal channel), stand the crash
    // nav down, take car control away, and forget any previous cache.
    void OnlinePause::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        meSubState = E_SUBSTATE_LOADING_SCREEN;

        // DWARF locals cpp:86 / :90 / :95.
        GuiEventShowHideHud lShowHideHud;
        lShowHideHud.mbShow = false;
        mpStateInterface->OutputInternalState(lShowHideHud);

        GuiEventActivateCrashNav lActivateCrashNav;
        lActivateCrashNav.muActivate = 0u;
        lActivateCrashNav.muParam = 0;
        mpStateInterface->OutputGuiEvent(lActivateCrashNav);

        GuiRequestCarControlChangeEvent lChangeEvent;
        lChangeEvent.mbPlayerShouldHaveControl = false;
        mpStateInterface->OutputGuiEvent(lChangeEvent);

        mpGuiCache = 0;
    }

    // Unbind the apt movie, stop listening, bring the crash nav back, post screen-closed and
    // give car control back.
    void OnlinePause::OnLeave()
    {
        mpStateInterface->PlayAptMovie(KPC_NO_MOVIE_NAME, KI_APT_MOVIE_LEVEL);
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // DWARF locals cpp:237 / :242; the X360-only 533 record between them has no DWARF
        // type (PS3 ids 518..521 sit at X360 528..536) and no payload store.
        GuiEventActivateCrashNav lActivateCrashNav;
        lActivateCrashNav.muActivate = 1u;
        lActivateCrashNav.muParam = 0;
        mpStateInterface->OutputGuiEvent(lActivateCrashNav);

        GuiEventScreenClosed lScreenClosed;
        mpStateInterface->OutputGuiEvent(lScreenClosed);

        GuiRequestCarControlChangeEvent lChangeEvent;
        lChangeEvent.mbPlayerShouldHaveControl = true;
        mpStateInterface->OutputGuiEvent(lChangeEvent);
    }

    // Drain the in-queue, then update the menu and step the load sequencer.
    void OnlinePause::Update()
    {


        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            switch (liEventId)
            {
                case KI_EVENT_ROUND_FINISHED:
                {
                    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 128);
                    CGS_ASSERT_AT(mpGuiCache->GetGuiTracker() != 0, "mpGuiCache->GetGuiTracker()", CGS_ARTIST_FILE, 129);
                    mpGuiCache->GetGuiTracker()->ClearTracker();

                    SendStateEvent(BrnGameState::GameStateModuleIO::IsShowtimeGameMode(mpGuiCache->GetGameMode())
                                       ? "TO_ST_POST" : "TO_ON_POST");
                    break;
                }

                case KI_EVENT_CONTROLLER_INPUT:
                    HandleControllerInput(lpEvent);
                    break;

                case KI_EVENT_OVERLAY_COMPLETE:
                    HandleOverlayComplete(lpEvent);
                    break;

                case KI_EVENT_GUI_CACHE:
                {
                    const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);
                    CGS_ASSERT_AT(lpCacheEvent->mpCachePointer != 0, "lpCacheEvent->mpCachePointer", CGS_ARTIST_FILE, 154);
                    if (mpGuiCache == 0)
                    {
                        mpGuiCache = lpCacheEvent->mpCachePointer;
                        mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
                        mPauseOptions.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
                    }
                    break;
                }

                case KI_EVENT_LEAVE_GAME:
                {
                    GuiOverlayRequest lLeavingOverlayRequest;   // DWARF local cpp:168
                    lLeavingOverlayRequest.Construct("CNOnlLvgGame");
                    mpStateInterface->OutputGuiEvent(lLeavingOverlayRequest);
                    SendStateEvent("ADVANCE");
                    break;
                }

                case KI_EVENT_NETWORK_DISCONNECTED:
                {
                    GuiOverlayRequest lLostConnectionOverlayReq;   // DWARF local cpp:190
                    lLostConnectionOverlayReq.Construct("OnLostConn");
                    mpStateInterface->OutputGuiEvent(lLostConnectionOverlayReq);
                    break;
                }

                default:
                    CGS_FAIL_STREAM_AT("Unexpected event received : " << liEventId << " in " << CGS_ARTIST_FILE << " at line " << 199 << "\n", CGS_ARTIST_FILE, 199);
                    break;
            }
        }

        mpInGuiEventQueue->Clear();

        mPauseOptions.Update();
        CheckForCompletedLoads();
    }

    // LOADING_SCREEN: once the screen's package is in, play its movie and wait for the menu's
    // apt components. LOADING_COMPONENTS: once they are all initialised, build and dress the
    // three-row menu and move to PROMPT. (The console reaches the cache unguarded in the first
    // state: the cache event is always drained by Update before this runs.)
    void OnlinePause::CheckForCompletedLoads()
    {
        switch (meSubState)
        {
            case E_SUBSTATE_LOADING_SCREEN:
                if (mpGuiCache->EnsureResourcesAreLoaded(maResourceTuplesToLoad,
                                                         static_cast<u32>(miNumResourcesToLoad)))
                {
                    mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[KI_RESOURCE_ID_ONLINE_PAUSE],
                                                   KI_APT_MOVIE_LEVEL);
                    meSubState = E_SUBSTATE_LOADING_COMPONENTS;
                }
                break;

            case E_SUBSTATE_LOADING_COMPONENTS:
                if (mpGuiCache != 0 && mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
                {
                    mPauseOptions.Construct(KAC_PAUSE_OPTIONS_COMPONENT, mpStateInterface,
                                            KI_NUM_COMPONENTS_TO_LOAD, 0, KU_NO_APT_ID);
                    mPauseOptions.SetupMenu(KI_NUM_COMPONENTS_TO_LOAD, true);
                    for (s32 liOption = 0; liOption < KI_NUM_COMPONENTS_TO_LOAD; ++liOption)
                    {
                        mPauseOptions.SetText(liOption, KAPC_PAUSE_OPTION_STRING_IDS[liOption]);
                    }
                    meSubState = E_SUBSTATE_PROMPT;
                }
                break;

            default:
                break;
        }
    }

    // PROMPT only: up/down move the highlight, back leaves, select acts on the highlighted row
    // (continue leaves; quit raises the leave-game question; the debug row asks for the round
    // to finish, then leaves).
    void OnlinePause::HandleControllerInput(const CgsModule::Event* lpEvent)
    {
        if (meSubState != E_SUBSTATE_PROMPT)
        {
            return;
        }

        const CgsGui::GuiEventControllerInputPressed* lpControllerEvent =    // DWARF local cpp:262
            reinterpret_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent);
        switch (lpControllerEvent->miButtonId)
        {
            case KI_ACTION_BACK:
            case KI_ACTION_BACK_ALT:
                SendStateEvent("GO_BACK");
                break;

            case KI_ACTION_SELECT:
                switch (mPauseOptions.GetHighlightedIndex())
                {
                    case KI_OPTION_CONTINUE:
                        SendStateEvent("GO_BACK");
                        break;

                    case KI_OPTION_QUIT:
                    {
                        GuiOverlayRequest lAskToLeaveOverlayRequest;   // DWARF local cpp:291
                        lAskToLeaveOverlayRequest.Construct("GMOnlLvGmQn");
                        mpStateInterface->OutputGuiEvent(lAskToLeaveOverlayRequest);
                        break;
                    }

                    case KI_OPTION_FINISH_ROUND:
                    {
                        GuiEventNetworkFinishRound lFinishRoundEvent;   // DWARF local cpp:303
                        mpStateInterface->OutputGuiEvent(lFinishRoundEvent);
                        SendStateEvent("GO_BACK");
                        break;
                    }

                    default:
                        CGS_FAIL_AT("Invalid pause option selected", CGS_ARTIST_FILE, 317);
                        break;
                }
                break;

            case KI_ACTION_MENU_UP:
                mPauseOptions.HighlightPrevious();
                break;

            case KI_ACTION_MENU_DOWN:
                mPauseOptions.HighlightNext();
                break;

            default:
                break;
        }
    }

    // The leave-game question was answered OK: ask the game to leave.
    void OnlinePause::HandleOverlayComplete(const CgsModule::Event* lpOverlayCompleteEvent)
    {
        CGS_ASSERT_AT(lpOverlayCompleteEvent != 0, "lpOverlayCompleteEvent", CGS_ARTIST_FILE, 364);

        const GuiOverlayCompletePayload* lpPayload =
            reinterpret_cast<const GuiOverlayCompletePayload*>(lpOverlayCompleteEvent);

        if (lpPayload->mOverlayId == CgsIDCompress("GMOnlLvGmQn") &&
            lpPayload->meLeaveMethod == GuiOverlayCompleteEvent::E_LEAVEMETHOD_OK)
        {
            GuiEventNetworkQuitPlaying lQuitPlayingEvent;   // DWARF local cpp:367
            mpStateInterface->OutputGuiEvent(lQuitPlayingEvent);
        }
    }
}
