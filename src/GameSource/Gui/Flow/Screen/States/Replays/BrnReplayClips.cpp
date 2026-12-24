// BrnGui::ReplayClips -- the "RE_CLIPS" screen state, reconstructed from the console build.

#include "GameSource/Gui/Flow/Screen/States/Replays/BrnReplayClips.h"
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"   // CgsGui::GuiEventControllerInputPressed
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/Replays/BrnReplayClips.cpp"

#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                         // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                        // CgsGui::GuiAccessPointers
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"    // StateInterface / GuiEventNetworkSuspension
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"            // VariableEventQueue<18432,16>
#include "GameSource/Gui/BrnGuiCache.h"                                     // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                             // GuiEventActivateCrashNav / GuiFlow
#include "GameSource/Gui/BrnGuiShared.h"                                    // gGuiResourceIdentifier
#include "GameSource/Input/GameInputActions.h"                              // EGameInputActions
#include "GameSource/Replays/BrnReplayReels.h"                              // BrnReplays::Reel
#include "rw/core/stdc/util.h"                                              // rw::core::stdc::Min / Max

namespace BrnGui
{
namespace
{
    typedef CgsModule::VariableEventQueue<18432, 16> InGuiEventQueue;

    const s32 KI_CHANNEL_GUI_OUT = 40;

    const s32 KI_EVENT_CONTROLLER_PRESSED = 6;

    // gGuiResourceIdentifier ids: [155] "ReplaysClips" (level 3), [162] "ReplaysInfo" (level 4).
    const u32 KU_REPLAYS_CLIPS_RESOURCE = 155;
    const u32 KU_REPLAYS_INFO_RESOURCE  = 162;
    const s32 KI_CLIPS_MOVIE_LEVEL      = 3;
    const s32 KI_INFO_MOVIE_LEVEL       = 4;

    const s32 KI_NUM_MENU_ROWS = 6;   // one row per replay reel

}

const s32 ReplayClips::maiEventToObserve[1] = { KI_EVENT_CONTROLLER_PRESSED };
const s32 ReplayClips::miNumEventsObserved  = 1;

const CgsGui::sResourceTuple ReplayClips::maResourcesToLoad[1] =
{
    { KU_REPLAYS_CLIPS_RESOURCE, CgsGui::E_GUI_RESOURCETYPE_APT },
};
const u32 ReplayClips::muNumResourcesToLoad = 1;

const CgsGui::sResourceTuple ReplayClips::maInfoResourcesToLoad[1] =
{
    { KU_REPLAYS_INFO_RESOURCE, CgsGui::E_GUI_RESOURCETYPE_APT_LOADING_SCREEN },
};

void ReplayClips::OnEnter()
{
    mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

    mpGuiCache      = mpStateInterface->GetAccessPointers()->GetGuiCache();
    meInternalState = E_INTERNALSTATE_LOADRESOURCES;

    mSlotMenu.Construct("MenuItem", mpStateInterface, KI_NUM_MENU_ROWS, 0, Selectable::K_INVALID_ID);
    mButtonsAnimComponent.Construct("buttons_anim", mpStateInterface, 0);
    miNumSlotsShown = 0;
}

void ReplayClips::OnLeave()
{
    if (meInternalState == E_INTERNALSTATE_RUNNING)
        mSlotMenu.Clear();

    mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
    mpStateInterface->PlayAptMovie("", KI_CLIPS_MOVIE_LEVEL);
    meInternalState = E_INTERNALSTATE_LEFT;
}

void ReplayClips::Update()
{


    switch (meInternalState)
    {
    case E_INTERNALSTATE_LOADRESOURCES:
        meInternalState = E_INTERNALSTATE_LOADRESOURCES;
        if (!UpdateLoadResources())
            break;
        /* fallthrough */

    case E_INTERNALSTATE_WFINIT:
        meInternalState = E_INTERNALSTATE_WFINIT;
        if (!UpdateWFInit())
            break;
        /* fallthrough */

    case E_INTERNALSTATE_RUNNING:
        meInternalState = E_INTERNALSTATE_RUNNING;
        UpdateRunning();
        break;

    case E_INTERNALSTATE_LEFT:
        break;

    default:
        // Streamed in place, as ARTIST builds it (cpp:141).
        CGS_FAIL_STREAM_AT("Invalid internal state : " << meInternalState << "\n",
                             CGS_ARTIST_FILE, 141);
        break;
    }

    mpInGuiEventQueue->Clear();
}

bool ReplayClips::UpdateLoadResources()
{
    if (!mpGuiCache->EnsureResourcesAreLoaded(maInfoResourcesToLoad, 1))
        return false;
    if (!mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, 1))
        return false;

    mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
    mSlotMenu.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);

    mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[KU_REPLAYS_CLIPS_RESOURCE],
                                   KI_CLIPS_MOVIE_LEVEL);
    if (!mpGuiCache->IsReplayInfoVisible())
    {
        mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[KU_REPLAYS_INFO_RESOURCE],
                                       KI_INFO_MOVIE_LEVEL);
        mpGuiCache->mbReplayInfoVisible = true;
    }
    return true;
}

bool ReplayClips::UpdateWFInit()
{
    if (!mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
        return false;

    mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
    RefreshSlots();
    return true;
}

void ReplayClips::UpdateRunning()
{


    const CgsModule::Event* lpEvent;
    s32 liSize;
    for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liSize);
         lpEvent != 0;
         liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liSize))
    {
        if (liEventId == KI_EVENT_CONTROLLER_PRESSED && HandleControllerInputPressed(lpEvent) == true)
            return;
    }

    if (miNumSlotsShown != mpGuiCache->GetReplayNumberSlotsUsed())
        RefreshSlots();
    mSlotMenu.Update();
}

void ReplayClips::RefreshSlots()
{
    miNumSlotsShown = mpGuiCache->GetReplayNumberSlotsUsed();
    mSlotMenu.SetupMenu(miNumSlotsShown, true);

    for (s32 liSlotIndex = 0; liSlotIndex < miNumSlotsShown; ++liSlotIndex)
    {
        mSlotMenu.SetText(liSlotIndex, mpGuiCache->GetReplayReelForSlot(liSlotIndex)->macName);
    }

    if (miNumSlotsShown > 0)
    {
        const s32 liSlot = rw::core::stdc::Max(0, rw::core::stdc::Min(miNumSlotsShown - 1, mpGuiCache->miReplayCurrentSlot));
        mSlotMenu.HighlightIndex(liSlot);
        mpGuiCache->miReplayCurrentSlot = liSlot;
        mButtonsAnimComponent.AddOutputAptViewState("apt_Transition", "items", false);
    }
    else
    {
        mButtonsAnimComponent.AddOutputAptViewState("apt_Transition", "empty", false);
    }
}

bool ReplayClips::HandleControllerInputPressed(const CgsModule::Event* lpEvent)
{
    if (meInternalState != E_INTERNALSTATE_RUNNING)
        return false;

    const CgsGui::GuiEventControllerInputPressed* lpPress = static_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent);
    switch (lpPress->miButtonId)
    {
    case E_GAMEINPUTACTIONS_GUI_LSHOULDER:
    {
        GuiReplaySetModeEvent lSetMode;
        lSetMode.miMode = 0;
        mpStateInterface->OutputGuiEvent(lSetMode);

        CGS_ASSERT_AT(mpGuiCache->IsReplayInfoVisible(), "mpGuiCache->IsReplayInfoVisible()", CGS_ARTIST_FILE, 320);
        mpStateInterface->PlayAptMovie("", KI_INFO_MOVIE_LEVEL);
        mpGuiCache->mbReplayInfoVisible = false;
        mpGuiCache->UnloadResources(maInfoResourcesToLoad, 1);
        mpGuiCache->miReplayCurrentSlot = -1;
        SendStateEvent("TOGGLE_LEFT");
        return true;
    }

    case E_GAMEINPUTACTIONS_GUI_RSHOULDER:
    {
        GuiReplaySetModeEvent lSetMode;
        lSetMode.miMode = 0;
        mpStateInterface->OutputGuiEvent(lSetMode);

        CGS_ASSERT_AT(mpGuiCache->IsReplayInfoVisible(), "mpGuiCache->IsReplayInfoVisible()", CGS_ARTIST_FILE, 340);
        mpStateInterface->PlayAptMovie("", KI_INFO_MOVIE_LEVEL);
        mpGuiCache->mbReplayInfoVisible = false;
        mpGuiCache->UnloadResources(maInfoResourcesToLoad, 1);
        mpGuiCache->miReplayCurrentSlot = -1;
        SendStateEvent("TOGGLE_RIGHT");
        return true;
    }

    case E_GAMEINPUTACTIONS_GUI_UP:
        if (mpGuiCache->GetReplayNumberSlotsUsed() > 0 && mSlotMenu.HighlightPrevious() == true)
        {
            mpGuiCache->miReplayCurrentSlot = mSlotMenu.GetHighlightedIndex();
            return false;
        }
        break;

    case E_GAMEINPUTACTIONS_GUI_DOWN:
        if (mpGuiCache->GetReplayNumberSlotsUsed() > 0 && mSlotMenu.HighlightNext() == true)
        {
            mpGuiCache->miReplayCurrentSlot = mSlotMenu.GetHighlightedIndex();
            return false;
        }
        break;

    case E_GAMEINPUTACTIONS_GUI_CANCEL:
    {
        GuiReplaySetModeEvent lSetMode;
        lSetMode.miMode = 0;
        mpStateInterface->OutputGuiEvent(lSetMode);

        CGS_ASSERT_AT(mpGuiCache->IsReplayInfoVisible(), "mpGuiCache->IsReplayInfoVisible()", CGS_ARTIST_FILE, 384);
        mpStateInterface->PlayAptMovie("", KI_INFO_MOVIE_LEVEL);
        mpGuiCache->mbReplayInfoVisible = false;
        mpGuiCache->UnloadResources(maInfoResourcesToLoad, 1);
        mpGuiCache->miReplayCurrentSlot = -1;

        CgsGui::GuiEventNetworkSuspension lSuspend;
        lSuspend.meSuspensionType = CgsGui::GuiEventNetworkSuspension::E_SUSPENSION_TYPE_SUSPEND;
        mpStateInterface->OutputGuiEvent(lSuspend);

        GuiEventActivateCrashNav lActivate;
        lActivate.muActivate = 1u;
        lActivate.muParam = 0;
        mpStateInterface->OutputGuiEvent(lActivate);

        mpStateInterface->OutputGuiEvent(CgsGui::GuiEvent<533>());   // X360-only id, no payload written (0x824D3E88)

        SendStateEvent("GO_BACK");
        return true;
    }

    case E_GAMEINPUTACTIONS_GUI_SELECT:
        if (mpGuiCache->GetReplayNumberSlotsUsed() > 0)
        {
            mpGuiCache->miReplayCurrentSlot = mSlotMenu.GetHighlightedIndex();
            SendStateEvent("ADVANCE");
        }
        return true;

    case E_GAMEINPUTACTIONS_GUI_OPTION1:
        if (mpGuiCache->GetReplayNumberSlotsUsed() > 0)
        {
            GuiReplayDeleteReelEvent lDelete;
            lDelete.miReel = mpGuiCache->ReplayConvertGuiSlotIndexToReelIndex(mSlotMenu.GetHighlightedIndex());
            mpStateInterface->OutputGuiEvent(lDelete);
        }
        break;
    }
    return false;
}
}
