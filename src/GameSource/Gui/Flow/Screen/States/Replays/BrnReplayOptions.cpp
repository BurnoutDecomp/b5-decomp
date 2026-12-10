// BrnGui::ReplayOptions -- the "RE_OPTIONS" screen state, reconstructed from the console build.

#include "GameSource/Gui/Flow/Screen/States/Replays/BrnReplayOptions.h"
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"   // CgsGui::GuiEventControllerInputPressed
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/Replays/BrnReplayOptions.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                         // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                        // CgsGui::GuiAccessPointers
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"    // StateInterface / GuiEventClearScreenSet
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"            // VariableEventQueue<18432,16>
#include "GameSource/Gui/BrnGuiCache.h"                                     // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                             // GuiEventActivateCrashNav / GuiOverlayRequest / GuiFlow
#include "GameSource/Gui/BrnGuiShared.h"                                    // gGuiResourceIdentifier
#include "GameSource/Input/GameInputActions.h"                              // EGameInputActions

namespace BrnGui
{
namespace
{
    typedef CgsModule::VariableEventQueue<18432, 16> InGuiEventQueue;

    const s32 KI_CHANNEL_GUI_OUT    = 40;
    const s32 KI_CHANNEL_VIEW_STATE = 41;

    const s32 KI_EVENT_CONTROLLER_PRESSED = 6;

    // gGuiResourceIdentifier ids: [157] "ReplaysOptions" (level 3), [162] "ReplaysInfo" (level 4).
    const u32 KU_REPLAYS_OPTIONS_RESOURCE = 157;
    const u32 KU_REPLAYS_INFO_RESOURCE    = 162;
    const s32 KI_OPTIONS_MOVIE_LEVEL      = 3;
    const s32 KI_INFO_MOVIE_LEVEL         = 4;

    // The two options each toggle offers; option 0 of the on/off rows is "on".
    const s32 KI_NUM_TOGGLE_OPTIONS = 2;
    const s32 KI_OPTION_ON          = 0;
    const s32 KI_OPTION_PSP_QUALITY = 1;

    // PROVISIONAL NAME: no DWARF/PS3/SDK name found (ReplayOptions has no PS3 counterpart); ARTIST .data 0x82F27358 holds
    // the five toggle titles as non-const pointers, indexed by EOptionToggle, and UpdateWFInit loads each one from it
    // (0x824C00C0 / 0x824C00D0 / 0x824C00F4 / 0x824C011C / 0x824C013C).
    const char* KAPC_TOGGLE_TITLES[5] = { "$CAMERA", "$DISPLAY_REPLAY_HUD", "$EXPORT_QUALITY", "$SHOW_PLAYER_NAMES", "$SHOW_CREDITS" };

    const char* KAPC_CAMERA_OPTIONS[KI_NUM_TOGGLE_OPTIONS]  = { "$CHASE_CAMERA", "$BUMPER_CAMERA" };
    const char* KAPC_QUALITY_OPTIONS[KI_NUM_TOGGLE_OPTIONS] = { "$MAXIMUM_QUALITY", "$PSP_QUALITY" };
    const char* KAPC_ON_OFF_OPTIONS[KI_NUM_TOGGLE_OPTIONS]  = { "$BUTTON_ON", "$BUTTON_OFF" };


    // GuiReplayPlayReelEvent (console id 526): { 8, 526, 12 } + the reel index and three flag
    // bytes, 20 bytes. The console never writes the fourth byte. No constructor: the DWARF
    // GuiReplayPlayReelEvent (BrnGuiEventTypeDefs.h:6289) has none, and ARTIST PlayReel
    // (0x824D4630) stores only the four fields it sets.
    struct GuiReplayPlayReelWire : public CgsGui::GuiEvent<526>
    {
        s32 miReel;          // +0x0C
        u8  mbExport;        // +0x10 (the cache's exporting byte)
        u8  mbFlag11;        // +0x11 FLAG: role not recovered; always 1 here
        u8  mbPspQuality;    // +0x12 (the export-quality toggle is on "$PSP_QUALITY")
        u8  muReserved;      // +0x13 (never written by the console)
    };

    // The director's camera-type request (console id 591): { 4, 591, 12 } + the camera, 16 bytes.
    struct GuiEventSetCameraTypeWire : public CgsGui::GuiEvent<591>
    {
        s32 miCameraType;   // payload +0x00 (0 chase, 1 bumper)
    };


    // The clear-screen record {8, 25, 12} on channel 40 (OutputGuiEvent) or 41 (OutputViewState).
    void PostClearScreen(CgsGui::StateInterface* lpStateInterface,
                         CgsGui::GuiEventClearScreenSet::EClearScreen leClearScreen)
    {
        CgsGui::GuiEventClearScreenSet lEvent;
        lEvent.meClearScreen = leClearScreen;
        lEvent.mfAlpha       = 1.0f;
        lpStateInterface->OutputGuiEvent(lEvent);
    }

    void PostClearScreenViewState(CgsGui::StateInterface* lpStateInterface,
                                  CgsGui::GuiEventClearScreenSet::EClearScreen leClearScreen)
    {
        CgsGui::GuiEventClearScreenSet lEvent;
        lEvent.meClearScreen = leClearScreen;
        lEvent.mfAlpha       = 1.0f;
        lpStateInterface->OutputViewState(lEvent);
    }

    template <typename TWire>
    void PostOut(CgsGui::StateInterface* lpStateInterface, TWire& lrWire)
    {
        lpStateInterface->OutputGuiEvent(lrWire);
    }
}

const s32 ReplayOptions::maiEventToObserve[1] = { KI_EVENT_CONTROLLER_PRESSED };
const s32 ReplayOptions::miNumEventsObserved  = 1;

const CgsGui::sResourceTuple ReplayOptions::maResourcesToLoad[1] =
{
    { KU_REPLAYS_OPTIONS_RESOURCE, CgsGui::E_GUI_RESOURCETYPE_APT },
};
const u32 ReplayOptions::muNumResourcesToLoad = 1;

const CgsGui::sResourceTuple ReplayOptions::maInfoResourcesToLoad[1] =
{
    { KU_REPLAYS_INFO_RESOURCE, CgsGui::E_GUI_RESOURCETYPE_APT_LOADING_SCREEN },
};

void ReplayOptions::OnEnter()
{
    mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

    mpGuiCache      = mpStateInterface->GetAccessPointers()->GetGuiCache();
    meInternalState = E_INTERNALSTATE_LOADRESOURCES;

    mOptionToggles.Construct("MenuToggle", mpStateInterface, E_OPTION_TOGGLE_COUNT, 0,
                             Selectable::K_INVALID_ID);
    mOptionToggles.SetupGroup(E_OPTION_TOGGLE_COUNT, true);

    // This screen posts the clear-screen record on the plain out channel.
    PostClearScreen(mpStateInterface,
                    CgsGui::GuiEventClearScreenSet::E_CLEAR_SCREEN_INACTIVE);

    GuiEventActivateCrashNav lDeactivate;
    lDeactivate.muActivate = 0u;
    lDeactivate.muParam = 0;
    PostOut(mpStateInterface, lDeactivate);

    // Back from an export: confirm it.
    if (mpGuiCache->mbReplayExporting)
    {
        GuiOverlayRequest lOverlay;
        lOverlay.Construct("ReplayExOK");
        PostOut(mpStateInterface, lOverlay);
        mpGuiCache->mbReplayExporting = false;
    }
}

void ReplayOptions::OnLeave()
{
    mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
    mpStateInterface->PlayAptMovie("", KI_OPTIONS_MOVIE_LEVEL);
    meInternalState = E_INTERNALSTATE_LEFT;
}

void ReplayOptions::Update()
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
        // Streamed in place, as ARTIST builds it (cpp:182).
        CGS_FAIL_STREAM_AT("Invalid internal state : " << meInternalState << "\n",
                             CGS_ARTIST_FILE, 182);
        break;
    }

    mpInGuiEventQueue->Clear();
}

bool ReplayOptions::UpdateLoadResources()
{
    if (!mpGuiCache->EnsureResourcesAreLoaded(maInfoResourcesToLoad, 1))
        return false;
    if (!mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, 1))
        return false;

    mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
    mOptionToggles.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache, true);

    mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[KU_REPLAYS_OPTIONS_RESOURCE],
                                   KI_OPTIONS_MOVIE_LEVEL);
    if (!mpGuiCache->IsReplayInfoVisible())
    {
        mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[KU_REPLAYS_INFO_RESOURCE],
                                       KI_INFO_MOVIE_LEVEL);
        mpGuiCache->mbReplayInfoVisible = true;
    }
    return true;
}

bool ReplayOptions::UpdateWFInit()
{
    if (!mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
        return false;

    mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);

    mOptionToggles.SetupToggle(E_OPTION_TOGGLE_CAMERA, KI_NUM_TOGGLE_OPTIONS, true,
                               KAPC_TOGGLE_TITLES[E_OPTION_TOGGLE_CAMERA], KAPC_CAMERA_OPTIONS, 0);
    mOptionToggles.SetupToggle(E_OPTION_TOGGLE_EXPORT_QUALITY, KI_NUM_TOGGLE_OPTIONS, true,
                               KAPC_TOGGLE_TITLES[E_OPTION_TOGGLE_EXPORT_QUALITY], KAPC_QUALITY_OPTIONS, 0);
    mOptionToggles.SetupToggle(E_OPTION_TOGGLE_DISPLAY_HUD, KI_NUM_TOGGLE_OPTIONS, true,
                               KAPC_TOGGLE_TITLES[E_OPTION_TOGGLE_DISPLAY_HUD], KAPC_ON_OFF_OPTIONS, 0);
    mOptionToggles.SetupToggle(E_OPTION_TOGGLE_SHOW_CREDITS, KI_NUM_TOGGLE_OPTIONS, true,
                               KAPC_TOGGLE_TITLES[E_OPTION_TOGGLE_SHOW_CREDITS], KAPC_ON_OFF_OPTIONS, 0);
    mOptionToggles.SetupToggle(E_OPTION_TOGGLE_SHOW_PLAYER_NAMES, KI_NUM_TOGGLE_OPTIONS, true,
                               KAPC_TOGGLE_TITLES[E_OPTION_TOGGLE_SHOW_PLAYER_NAMES], KAPC_ON_OFF_OPTIONS, 0);

    mOptionToggles.HighlightItem(E_OPTION_TOGGLE_CAMERA, mpGuiCache->miReplayCamera);
    mOptionToggles.HighlightItem(E_OPTION_TOGGLE_DISPLAY_HUD, !mpGuiCache->mbReplayDisplayHud);
    mOptionToggles.HighlightItem(E_OPTION_TOGGLE_EXPORT_QUALITY,
                                 !mpGuiCache->mbReplayExportMaximumQuality);
    mOptionToggles.HighlightItem(E_OPTION_TOGGLE_SHOW_PLAYER_NAMES,
                                 !mpGuiCache->mbRenderReplayPlayerNames);
    mOptionToggles.HighlightItem(E_OPTION_TOGGLE_SHOW_CREDITS, !mpGuiCache->mbReplayShowCredits);
    return true;
}

void ReplayOptions::UpdateRunning()
{
    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventId;

    // No DWARF entry covers this function. ARTIST 0x824DF6E8 / 0x824DF714 reload the queue pointer (this + 0x18)
    // at each call and store nothing into the event pointer or size first: no queue local, no initialisers.
    for (liEventId = reinterpret_cast<InGuiEventQueue*>(mpInGuiEventQueue)->GetFirstEvent(&lpEvent, &liEventSize);
         lpEvent != 0;
         liEventId = reinterpret_cast<InGuiEventQueue*>(mpInGuiEventQueue)->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
    {
        if (liEventId == KI_EVENT_CONTROLLER_PRESSED)
            HandleControllerInputPressed(lpEvent);
    }

    mOptionToggles.Update();
}

void ReplayOptions::HandleControllerInputPressed(const CgsModule::Event* lpEvent)
{
    if (meInternalState != E_INTERNALSTATE_RUNNING)
        return;

    const CgsGui::GuiEventControllerInputPressed* lpPress = static_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent);
    switch (lpPress->miButtonId)
    {
    case E_GAMEINPUTACTIONS_GUI_UP:
        mOptionToggles.HighlightPrevious(false);
        break;

    case E_GAMEINPUTACTIONS_GUI_DOWN:
        mOptionToggles.HighlightNext(false);
        break;

    case E_GAMEINPUTACTIONS_GUI_LEFT:
        mOptionToggles.HighlightPreviousItem();
        break;

    case E_GAMEINPUTACTIONS_GUI_RIGHT:
        mOptionToggles.HighlightNextItem();
        break;

    case E_GAMEINPUTACTIONS_GUI_CANCEL:
        SendStateEvent("GO_BACK");
        break;

    case E_GAMEINPUTACTIONS_GUI_SELECT:
        mpGuiCache->mbReplayExporting = false;
        PlayReel(mpGuiCache->miReplayCurrentSlot);
        break;

    case E_GAMEINPUTACTIONS_GUI_OPTION1:
        mpGuiCache->mbReplayExporting = true;
        PlayReel(mpGuiCache->miReplayCurrentSlot);
        break;

    default:
        break;
    }
}

void ReplayOptions::PlayReel(s32 liSlotIndex)
{
    CGS_ASSERT_AT(liSlotIndex >= 0, "liSlotIndex >= 0", CGS_ARTIST_FILE, 458);
    CGS_ASSERT_AT(liSlotIndex < mpGuiCache->GetReplayNumberSlotsUsed(),
               "liSlotIndex < mpGuiCache->GetReplayNumberSlotsUsed()", CGS_ARTIST_FILE, 459);

    const MenuToggle* lpQualityToggle = mOptionToggles.GetSelectable(E_OPTION_TOGGLE_EXPORT_QUALITY);

    GuiReplayPlayReelWire lPlayReel;
    lPlayReel.miReel       = mpGuiCache->ReplayConvertGuiSlotIndexToReelIndex(liSlotIndex);
    lPlayReel.mbExport     = mpGuiCache->mbReplayExporting;
    lPlayReel.mbFlag11     = 1;
    lPlayReel.mbPspQuality = lpQualityToggle->mItemText.GetHighlightedIndex() == KI_OPTION_PSP_QUALITY;
    PostOut(mpStateInterface, lPlayReel);

    GuiEventActivateCrashNav lActivate;
    lActivate.muActivate = 1u;
    lActivate.muParam = 0;
    PostOut(mpStateInterface, lActivate);

    CGS_ASSERT_AT(mpGuiCache->IsReplayInfoVisible(), "mpGuiCache->IsReplayInfoVisible()", CGS_ARTIST_FILE, 476);
    mpStateInterface->PlayAptMovie("", KI_INFO_MOVIE_LEVEL);
    mpGuiCache->mbReplayInfoVisible = false;
    mpGuiCache->UnloadResources(maInfoResourcesToLoad, 1);

    mpGuiCache->mbRenderReplayPlayerNames =
        mOptionToggles.GetSelectable(E_OPTION_TOGGLE_SHOW_PLAYER_NAMES)->mItemText.GetHighlightedIndex() == KI_OPTION_ON;
    mpGuiCache->miReplayCamera =
        mOptionToggles.GetSelectable(E_OPTION_TOGGLE_CAMERA)->mItemText.GetHighlightedIndex();
    mpGuiCache->mbReplayDisplayHud =
        mOptionToggles.GetSelectable(E_OPTION_TOGGLE_DISPLAY_HUD)->mItemText.GetHighlightedIndex() == KI_OPTION_ON;
    mpGuiCache->mbReplayExportMaximumQuality =
        mOptionToggles.GetSelectable(E_OPTION_TOGGLE_EXPORT_QUALITY)->mItemText.GetHighlightedIndex() == KI_OPTION_ON;
    mpGuiCache->mbReplayShowCredits =
        mOptionToggles.GetSelectable(E_OPTION_TOGGLE_SHOW_CREDITS)->mItemText.GetHighlightedIndex() == KI_OPTION_ON;

    GuiEventSetCameraTypeWire lCamera; lCamera.miCameraType = mpGuiCache->miReplayCamera;
    PostOut(mpStateInterface, lCamera);

    PostClearScreenViewState(mpStateInterface,
                    CgsGui::GuiEventClearScreenSet::E_CLEAR_SCREEN_ACTIVE);

    SendStateEvent("ADVANCE");
}
}
