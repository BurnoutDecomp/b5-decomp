#include "GameSource/Gui/Flow/Screen/States/BrnOnlineViewChallenges.h"
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameSource/Gui/BrnGuiShared.h"
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include <cstdlib>
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlineViewChallenges.cpp"
namespace BrnGui {
namespace {
    // The player-count strings (read from the image).
    const char* KAPC_PLAYER_COUNTS[] = {"2", "3", "4", "5", "6", "7", "8"};
    template<class T> void Output(CgsGui::StateInterface* state, T& event)
    {
        state->OutputGuiEvent(event);
    }
}
const s32 OnlineViewChallenges::maiEventToObserve[5] = {14, 21, 6, 64, 581};

// The challenges screen's apt package (read from the image).
const CgsGui::sResourceTuple OnlineViewChallenges::maResourceTuplesToLoad[] =
    { { 187, CgsGui::E_GUI_RESOURCETYPE_APT } };
const s32 OnlineViewChallenges::miNumResourcesToLoad = 1;
const char* OnlineViewChallenges::KAPC_ANIMATION_STATES[2] = { "visible", "invisible" };

// ARTIST 0x824A1D68.
void OnlineViewChallenges::OnEnter()
{
    mpStateInterface->RegisterForEvents(maiEventToObserve, 5);
    mChallengeToggle.Construct("optionToggle_0", mpStateInterface, 0, Selectable::K_INVALID_ID);
    mChallengeListComponent.Construct("ChallengeList", mpStateInterface, 0);
    mUpArrowAnimation.Construct("UpArrowAnimation", mpStateInterface, 0);
    mDownArrowAnimation.Construct("DownArrowAnimation", mpStateInterface, 0);
    meSubState = E_SUBSTATE_LOADING_SCREEN;
    mpGuiCache = 0;
    // DWARF locals cpp:104 / :109 / :113.
    GuiEventActivateCrashNav lActivateCrashNav;
    lActivateCrashNav.muActivate = 0u;
    lActivateCrashNav.muParam = 0;
    mpStateInterface->OutputGuiEvent(lActivateCrashNav);

    GuiEventShowHideHud lShowHideHudEvent;
    lShowHideHudEvent.mbShow = false;
    mpStateInterface->OutputGuiEvent(lShowHideHudEvent);

    GuiEventFreeburnChallengeRequestEveryPlayerStatus lRequestCompletionStatus;
    mpStateInterface->OutputGuiEvent(lRequestCompletionStatus);
}

// ARTIST 0x824A1EC8.
void OnlineViewChallenges::OnLeave()
{
    mpStateInterface->UnRegisterForEvents(maiEventToObserve, 5);
    mpStateInterface->PlayAptMovie("", 3);
    // DWARF local cpp:209.
    GuiEventTickerClearMessages lClearTicker;
    lClearTicker.mbForceFadeOut = false;
    lClearTicker.mbDeleteChallengeMessages = false;
    mpStateInterface->OutputGuiEvent(lClearTicker);
}

// ARTIST 0x82487A30.
void OnlineViewChallenges::HandleGuiCacheEvent(const CgsModule::Event* event)
{
    // The typed event is read twice and the adopted cache is reached through the member (ARTIST 0x82487AD4..0x82487B14:
    // `lwz r5,0(r27)` stored to the member, then `lwz r3,0x1978(r28)` before each registration); no cache local.
    const GuiEventCache* lpCacheEvent = static_cast<const GuiEventCache*>(event);
    CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0, "Invalid cache in OnlineViewChallenges::HandleGuiCacheEvent", CGS_ARTIST_FILE, 411);
    if (mpGuiCache == 0)
    {
        mpGuiCache = lpCacheEvent->mpCachePointer;
        mChallengeToggle.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache, true);
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mChallengeListComponent.GetName());
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mUpArrowAnimation.GetName());
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mDownArrowAnimation.GetName());
    }
}

// ARTIST 0x824A1F98.
void OnlineViewChallenges::CheckForCompletedLoads()
{
    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 227 /* ARTIST 0x824A1FD0 */);
    if (meSubState == E_SUBSTATE_LOADING_SCREEN)
    {
        if (mpGuiCache->EnsureResourcesAreLoaded(maResourceTuplesToLoad, miNumResourcesToLoad))
        {
            mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[maResourceTuplesToLoad[0].muId], 3);
            meSubState = E_SUBSTATE_LOADING_COMPONENTS;
        }
    }
    else if (meSubState == E_SUBSTATE_LOADING_COMPONENTS && mpGuiCache != 0 &&
             mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
    {
        mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
        meSubState = E_SUBSTATE_SELECTING_PARAMS;
        ShowScreen();
    }
}

// ARTIST 0x8248E1F8. Rewritten from DWARF (locals laSelectableIDs :434 / liIndex :435) and the PS3 line table
// (BrnOnlineViewChallenges.cpp:432..:474): the ids are filled by a loop (:437..:439), the toggle's HighlightId is the header member
// (BrnMenuToggle.h:297), and the two arrows' Run calls are in the function itself (DWARF declares no UpdateArrows); each arrow is one
// Run per arm of its edge test (BrnAnimationComponent.h:66 inlined at :457 / :466), reading KAPC_ANIMATION_STATES (DWARF cpp:67).
void OnlineViewChallenges::ShowScreen()
{
    u64 laSelectableIDs[7];
    s32 liIndex;
    for (liIndex = 0; liIndex < 7; ++liIndex)
    {
        laSelectableIDs[liIndex] = liIndex + 2;
    }
    mChallengeToggle.Clear();
    mChallengeToggle.SetActive(true);
    mChallengeToggle.SetupMenuToggle(7, true, "$ONLINE_CHALLENGE_PLAYERS", KAPC_PLAYER_COUNTS, laSelectableIDs);
    mChallengeToggle.SetHighlightable(true);
    mChallengeToggle.SetHighlighted(true);
    mChallengeToggle.SetSelectable(true);
    mChallengeToggle.HighlightId(2);
    mChallengeListComponent.Setup(mpGuiCache, static_cast<s32>(mChallengeToggle.GetHighlightedId()), false);
    if (mChallengeListComponent.IsAtTopOfList())
        mUpArrowAnimation.Run(KAPC_ANIMATION_STATES[1]);
    else
        mUpArrowAnimation.Run(KAPC_ANIMATION_STATES[0]);
    if (mChallengeListComponent.IsAtBottomOfList())
        mDownArrowAnimation.Run(KAPC_ANIMATION_STATES[1]);
    else
        mDownArrowAnimation.Run(KAPC_ANIMATION_STATES[0]);
}

// ARTIST 0x824A2090. DWARF locals lbListChanged (:298), lStrStream (:300, the assert's) and lSuspensionEvent (:314); the PS3
// line table gives the arms' order (CANCEL :311..:324, list previous / next :331 / :337, the toggle :343 / :358 with the shared
// Setup tail :364) and the arrows' Run calls at :380 / :389 inside `if (lbListChanged)`. ARTIST's jump table (0x824A214C) puts
// the toggle's HighlightPrevious arm (id 43) before HighlightNext (id 44). The two arrows are the same per-arm Run pairs as ShowScreen.
void OnlineViewChallenges::HandleControllerInputSelectParams(const s32* lpControllerEvent)
{
    bool lbListChanged = false;
    CGS_ASSERT_STREAM_AT(lpControllerEvent != 0, "Invalid event sent to OnlineViewChallenges::HandleControllerInputSelectParams", CGS_ARTIST_FILE, 300);
    switch (lpControllerEvent[1])
    {
    case 50:
        if (mpGuiCache->GetEnteredOnlineViaEasyDrive())
        {
            CgsGui::GuiEventNetworkSuspension lSuspensionEvent;
            lSuspensionEvent.meSuspensionType = CgsGui::GuiEventNetworkSuspension::E_SUSPENSION_TYPE_SUSPEND;
            mpStateInterface->OutputGuiEvent(lSuspensionEvent);
            mpGuiCache->SetEnteredOnlineViaEasyDrive(false);
            SendStateEvent("GO_BACK_EASY");
        }
        else
        {
            SendStateEvent("GO_BACK");
        }
        break;
    case 41:
        lbListChanged = mChallengeListComponent.HighlightPrevious();
        break;
    case 42:
        lbListChanged = mChallengeListComponent.HighlightNext();
        break;
    case 43:
        if (mChallengeToggle.HighlightPrevious())
        {
            mChallengeListComponent.Setup(mpGuiCache, static_cast<s32>(mChallengeToggle.GetHighlightedId()), false);
            lbListChanged = true;
        }
        break;
    case 44:
        if (mChallengeToggle.HighlightNext())
        {
            mChallengeListComponent.Setup(mpGuiCache, static_cast<s32>(mChallengeToggle.GetHighlightedId()), false);
            lbListChanged = true;
        }
        break;
    }
    if (lbListChanged)
    {
        if (mChallengeListComponent.IsAtTopOfList())
            mUpArrowAnimation.Run(KAPC_ANIMATION_STATES[1]);
        else
            mUpArrowAnimation.Run(KAPC_ANIMATION_STATES[0]);
        if (mChallengeListComponent.IsAtBottomOfList())
            mDownArrowAnimation.Run(KAPC_ANIMATION_STATES[1]);
        else
            mDownArrowAnimation.Run(KAPC_ANIMATION_STATES[0]);
    }
}

// ARTIST 0x824AB580.
void OnlineViewChallenges::HandleControllerInput(const s32* event)
{
    CGS_ASSERT_STREAM_AT(event != 0, "Invalid event sent to OnlineViewChallenges::HandleControllerInput", CGS_ARTIST_FILE, 268);
    if (meSubState == E_SUBSTATE_SELECTING_PARAMS) HandleControllerInputSelectParams(event);
}

// ARTIST 0x824AECF8.
void OnlineViewChallenges::Update()
{
    // DWARF locals cpp:131..:133; the queue is reached through mpInGuiEventQueue at each use (ARTIST
    // reloads `lwz r3,0x18(r23)` before GetFirstEvent, GetNextEvent and Clear) and the three locals
    // are not initialised (no stores before 0x824AED14).
    typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;
    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventId;
    for (liEventId = reinterpret_cast<StateInputQueue*>(mpInGuiEventQueue)->GetFirstEvent(&lpEvent, &liEventSize);
         lpEvent;
         liEventId = reinterpret_cast<StateInputQueue*>(mpInGuiEventQueue)->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
    {
        switch (liEventId)
        {
        case 6: HandleControllerInput(reinterpret_cast<const s32*>(lpEvent)); break;
        case 64: HandleGuiCacheEvent(lpEvent); break;
        case 581: mChallengeListComponent.HandleEveryPlayerCompletionStatus(
            reinterpret_cast<const BrnGameState::GameStateModuleIO::FburnChallengeEveryPlayerStatusData*>(lpEvent)); break;
        case 14: break;
        case 21: break;
        default:
            // The unexpected-event line, as BrnBrnDebug::Update prints it (ARTIST 0x824AED98..0x824AEE34:
            // the filter-flag test, then the stream straight off gpDebugPrint with no null guard).
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint
                    << "Unexpected event received : " << liEventId
                    << " in " << CGS_ARTIST_FILE
                    << " at line " << 171 << "\n";
            }
            break;
        }
    }
    reinterpret_cast<StateInputQueue*>(mpInGuiEventQueue)->Clear();
    CheckForCompletedLoads();
    mChallengeToggle.Update();
    mChallengeListComponent.Update();
}
}

#undef CGS_ARTIST_FILE
