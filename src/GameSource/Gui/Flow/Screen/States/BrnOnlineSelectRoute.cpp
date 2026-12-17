// ===================================================================================
// BrnGui::OnlineSelectRoute -- the online route-selection screen state.
//   b5-decomp/src/GameSource/Gui/Flow/Screen/States/BrnOnlineSelectRoute.cpp
// ===================================================================================
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineSelectRoute.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameSource/Gui/Events/BrnGuiEventNetworkGameParams.h"
#include "GameSource/Gui/BrnGuiShared.h"
#include <cstring>
#include <cmath>
#include <vectorintrinsics.h>
#include "rw/math/vpu/vector2_operation.h"                                 // Min / Max / operator+ / operator/= (CalculateZoomFactor)
#include "GameSource/Gui/BrnGuiWorldDataController.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlineSelectRoute.cpp"
#include <cmath>                                                          // route-time rounding / map-icon distance
#include <cstring>                                                        // tracker and event payloads
#include "GameShared/GameClasses/Core/CgsAssert.h"                       // route invariants
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                  // CgsCore::SPrintf
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"              // raw controller payloads
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                      // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h" // StateInterface (language manager, out queue)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // state input queue
#include "GameSource/GameState/BrnGameStateSharedIO.h"                   // per-round route events
#include "GameSource/Gui/Events/BrnGuiEventNetworkGameParams.h"           // GUI event id 257 params
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"          // LanguageManager::FormatAndAddText
#include "GameSource/Gui/BrnGuiCache.h"                                  // GuiCache::GetGuiTracker
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                    // custom route update event
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                          // BrnGui::GuiOverlayRequest
#include "GameSource/Gui/BrnGuiShared.h"                                 // gGuiResourceIdentifier
#include "GameSource/Gui/BrnGuiWorldDataController.h"                       // landmark inventory
#include "SharedClasses/Gui/SatNav/BrnMapUtils.h"                        // map-space transforms
#include "GameSource/Gui/SatNav/BrnGuiTracker.h"                         // GuiTracker::GetRouteDistance
#include "GameSource/Input/GameInputActions.h"                           // GUI input ids
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
#include "GameShared/GameClasses/Graphics/CgsCamera.h"                 // KF_ASPECTRATIO_WIDESCREEN (0x82F2693C)

namespace BrnGui
{
namespace
{
    // ARTIST 8249E6C4, 8249EA2C and 8249EBC4: dot3 and the two
    // reciprocal-root refinements are VMX operations, including the zero select.
    static bool IsWithinRouteExclusion(const void* lpPoint, const void* lpPeer)
    {
        const __vector4 delta = __vsubfp(__lvx(lpPoint, 0), __lvx(lpPeer, 0));
        const __vector4 squared = __vmsum3fp(delta, delta);
        const __vector4 zero = __vspltisw(0);
        const __vector4 one = __vcfsx(__vspltisw(1), 0);
        const __vector4 half = __vcfsx(__vspltisw(1), 1);
        __vector4 estimate = __vrsqrtefp(squared);
        for (int i = 0; i < 2; ++i)
        {
            const __vector4 square = __vmulfp(estimate, estimate);
            const __vector4 halfEstimate = __vmulfp(estimate, half);
            const __vector4 residual = __vnmsubfp(squared, square, one);
            estimate = __vmaddfp(halfEstimate, residual, estimate);
        }
        const __vector4 length = __vsel(__vmulfp(squared, estimate), zero,
                                         __vcmpeqfp(squared, zero));
        CGS_ALIGN(16) f32 lanes[4];
        __stvx(length, lanes, 0);
        return lanes[0] < SelectRoutes::KF_MIN_CHECKPOINT_DISTANCE;   // 0x8204CA54
    }

    // The shortest route an online event accepts is SelectRoutes::KF_MIN_ROUTE_DISTANCE (DWARF
    // BrnSelectRoutes.h:51; ARTIST reads its symbol 0x8204CA50 here and in the main-option handler).

    // The GUI-out channel the overlay request rides.


    const s32 KI_EVENT_NETWORK_DISCONNECT = 44;
    const s32 KI_EVENT_NETWORK_IN_GAME    = 50;
    const s32 KI_EVENT_NETWORK_IN_GAME_FAILED = 51;

    // ARTIST K_MAP_LONG_DISPLAY_RECT, initialized at 0x82C53A10 and consumed at
    // OnlineSelectRoute::CalculateZoomFactor @0x8248F4AC.
    const Vector2 K_MAP_LONG_DISPLAY_RECT(591.0f, 411.0f);

    // ARTIST dword_8205F30C, read from the original IDB (10 big-endian words). The first
    // six are observed and forwarded to MainMapComponent; 213 is the wrapped SatNav view
    // state consumed by this state on teardown.

    typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;




    // The game-state cache mirrors the pointer-free 10 * 44 byte event array at +0xA800.
    // This is a typed view of that named storage member, matching OnlineGameOptionsSummary.
    typedef BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event OnlineModeEvent;

}
// ARTIST `unk_8205F5D0`, `unk_8205F5F0`, with exact ids and localized-string pointers verified by the bounded
// IDB read; re-read out of the image 2026-12-04 (x360rd). The text order differs from enum order: row 0 is
// Next Round (id 0), then Edit / Preset / Done.
const OnlineSelectRoute::MenuOptions OnlineSelectRoute::KA_MENU_OPTIONS[4] =
{
    { OnlineSelectRoute::E_MAIN_MENU_OPTION_EDIT,     "$ONLINE_SELECT_ROUTE_EDIT" },
    { OnlineSelectRoute::E_MAIN_MENU_OPTION_PRESET,   "$ONLINE_SELECT_ROUTE_PRESET" },
    { OnlineSelectRoute::E_MAIN_MENU_OPTION_NEXT,     "$CAPS_BUTTON_NEXT_ROUND" },
    { OnlineSelectRoute::E_MAIN_MENU_OPTION_FINISHED, "$CAPS_BUTTON_FINISHED" },
};
const OnlineSelectRoute::MenuOptions OnlineSelectRoute::KA_FINAL_MENU_OPTIONS[3] =
{
    { OnlineSelectRoute::E_MAIN_MENU_OPTION_EDIT,     "$ONLINE_SELECT_ROUTE_EDIT" },
    { OnlineSelectRoute::E_MAIN_MENU_OPTION_PRESET,   "$ONLINE_SELECT_ROUTE_PRESET" },
    { OnlineSelectRoute::E_MAIN_MENU_OPTION_FINISHED, "$CAPS_BUTTON_FINISHED" },
};
// ARTIST `unk_8205F608` and `unk_8205F620`, the .rdata tables that follow the two DWARF ones
// (0x8205F5D0 / 0x8205F5F0). ShowMainMenu forms each address with its own lis/addi pair
// (0x82492F64 / 0x82492F70 / 0x82492FAC / 0x82492FB8, one shape for all four tables); the XDK
// does that for the class statics above, and for two adjacent file-static constants it forms one
// base and offsets the other by 0x18 instead. They are therefore members of the same class,
// declared after the DWARF ones (the X360 header added them; PS3 DWARF predates stunt-run modes).
const OnlineSelectRoute::MenuOptions OnlineSelectRoute::KA_SPECIAL_MENU_OPTIONS[3] =
{
    { OnlineSelectRoute::E_MAIN_MENU_OPTION_PRESET,   "$ONLINE_SELECT_ROUTE_PRESET" },
    { OnlineSelectRoute::E_MAIN_MENU_OPTION_NEXT,     "$CAPS_BUTTON_NEXT_ROUND" },
    { OnlineSelectRoute::E_MAIN_MENU_OPTION_FINISHED, "$CAPS_BUTTON_FINISHED" },
};
const OnlineSelectRoute::MenuOptions OnlineSelectRoute::KA_SPECIAL_FINAL_MENU_OPTIONS[2] =
{
    { OnlineSelectRoute::E_MAIN_MENU_OPTION_PRESET,   "$ONLINE_SELECT_ROUTE_PRESET" },
    { OnlineSelectRoute::E_MAIN_MENU_OPTION_FINISHED, "$CAPS_BUTTON_FINISHED" },
};
// ARTIST 0x82F26870: "active", "inactive", "active_eventOnly" (the PS3-era DWARF declares two slots).
const char* OnlineSelectRoute::KPC_ANIMATION_STATES[3] =
{
    "active", "inactive", "active_eventOnly"
};
const f32 OnlineSelectRoute::KF_EVENT_ICON_FADE_TIME = 0.5f;
const f32 OnlineSelectRoute::KF_SECONDS_ROUND_VALUE = 5.0f;
const s32 OnlineSelectRoute::maiEventToObserve[10] = { 14, 16, 21, 6, 50, 51, 44, 8, 64, 213 };


    // the route screen and the shared online frame.
    const CgsGui::sResourceTuple OnlineSelectRoute::maResourceTuplesToLoad[] =
        { { 178, CgsGui::E_GUI_RESOURCETYPE_APT }, { 191, CgsGui::E_GUI_RESOURCETYPE_APT } };
    const s32 OnlineSelectRoute::miNumResourcesToLoad = 2;

    // ARTIST @0x82491210. The screen owns the top-level map and every movie clip named
    // here; the state switches from resource loading to component loading in Update.
    void OnlineSelectRoute::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, 10);

        MainMapComponent::MainMapParameterBundle lMapParameters;
        const Vector4 lViewRect(0.0f, 0.175f, 1.0f, 0.84027779f);
        lMapParameters.mv4ViewRect = lViewRect;
        const Vector4 lPaddingRect(0.4f, 0.18055555f, 0.95f, 0.83333331f);
        lMapParameters.mv4PaddingRect = lPaddingRect;
        lMapParameters.meMapType      = GuiEventRenderMainMap::E_MAPTYPE_MAINMAP;
        mMainMapComponent.Construct(mpStateInterface, &lMapParameters);
        mMainMapComponent.Prepare();
        mMainMapComponent.SetStickMapToScreenEdges(false, false, false, false);

        // ARTIST stores the icon manager, the map's active latch and the zero world centre here, before the first
        // component construct (0x82491310 / 0x82491314 / 0x82491318 ahead of the bctrl at 0x82491324); the
        // sub-state, cache pointer and flags follow the last construct (0x82491568..0x8249175C).
        mpIconManager = 0;
        mMainMapComponent.SetActive(true);
        mv2WorldCenterPoint.SetZero();

        mCrashNavBorough.Construct("Borough_mc", mpStateInterface, 0);
        mCursor.Construct("cursor_mc", mpStateInterface, 6.0f, 0.0f, 0.0f, 0);
        mCursor.SetBounds(mMainMapComponent.GetDisplayRect());
        mCursor.SetAlwaysSnap(true);

        mSelectRoutes.Construct("SelectRoutes", mpStateInterface, 0);
        mMenuOptions.Construct("MenuItem", mpStateInterface, 4, 0, SelectableGroup::KU64_NO_ID);
        mCurrentRoundDisplay.Construct("CurrentRoundTxt", mpStateInterface, 0);
        mEventNameValue.Construct("EventValue", mpStateInterface, 0);
        mTimeValue.Construct("TimeValue", mpStateInterface, 0);
        mDistanceValue.Construct("DistanceValue", mpStateInterface, 0);
        mCheckpointMenuAnimator.Construct("CheckpointMenu_anim", mpStateInterface, 0);
        mCursorAnimator.Construct("cursor_anim", mpStateInterface, 0);
        mInfoBackgroundAnimator.Construct("infobackground_anim", mpStateInterface, 0);
        mDistanceAnimator.Construct("distance_anim", mpStateInterface, 0);
        mTimeAnimator.Construct("time_anim", mpStateInterface, 0);
        mEventNameAnimator.Construct("event_name_anim", mpStateInterface, 0);
        mHelpBar.Construct("Button", 5, mpStateInterface, 0);
        mTitleText.Construct("TitleTxt", mpStateInterface, 0);

        mEventNameValue.SetAutoSize(true);
        meSubState                = E_SUBSTATE_LOADING_SCREEN;
        mpGuiCache                = 0;
        mRandom.Construct();
        mbWaitingForRoute         = false;
        mbEditingNewCheckpoint    = false;
        mbRouteEdited             = false;
        muSavedCheckpointId       = 0;
        mIconManagerOwnerId       = MapIconManager::E_CRASHNAV_MAP_ONLINE_SELECT_ROUTE;
    }

    // ARTIST @0x8249DC40. Remove the subscriptions, clear level 3, hide the main map on
    // both GUI routes, return icon ownership and destroy the live help bar.
    void OnlineSelectRoute::OnLeave()
    {
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, 10);

        // DWARF cpp:391 lShowHideSatNav; ARTIST posts the two satnav events (0x8249DC64..0x8249DCE4) before
        // the apt movie (0x8249DCE8..0x8249DD2C), then the filter-gated trace (0x8249DD48..0x8249DD6C).
        GuiEventShowHideSatNav lShowHideSatNav;
        lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_MAIN, false, 0.0f);
        mpStateInterface->OutputViewState(lShowHideSatNav);
        mpStateInterface->OutputInternalState(lShowHideSatNav);
        mpStateInterface->PlayAptMovie("", 3);

        meSubState = E_SUBSTATE_LEAVING_STATE;
        if (mpIconManager != 0)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint
                    << "MAPICONMANAGER: OnlineSelectRoute is calling ReleaseResources.\n";
            }

            mpIconManager->ReleaseResources(mpStateInterface, mIconManagerOwnerId);
            mpIconManager->mbIsActive = true;
        }
        mMainMapComponent.mbIsActive = true;
        mHelpBar.Destruct();
    }

    // ARTIST @0x824B0148. The queue gives the event payload after its wire header. Every
    // event is also passed through the embedded MainMapComponent before the frame update.
    void OnlineSelectRoute::Update()
    {

        const CgsModule::Event* lpEvent;
        s32 liEventSize;

        s32 liEventId;   // DWARF cpp:226; declared with the other two
        liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventId)
            {
            case KI_EVENT_CONTROLLER_INPUT_PRESSED:
                HandleControllerInput(reinterpret_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent));
                break;
            case KI_EVENT_GUI_CACHE:
                HandleGuiCacheEvent(lpEvent);
                break;
            case KI_EVENT_NETWORK_IN_GAME:
                HandleInGameEvent(lpEvent);
                break;
            case KI_EVENT_NETWORK_IN_GAME_FAILED:
                HandleInGameFailedEvent(lpEvent);
                break;
            case KI_EVENT_NETWORK_DISCONNECT:
                CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 292);
                mpGuiCache->SetDoDisconnectPopup(lpEvent);
                SendStateEvent("DISCONNECT");
                break;
            case KI_EVENT_CONTROLLER_AXIS:
                HandleControllerAxis(lpEvent);
                break;
            default:
                break;
            }

            mMainMapComponent.RecvEvent(lpEvent, liEventId);
            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        mv2WorldCenterPoint = mMainMapComponent.Update(mv2WorldCenterPoint);
        mpInGuiEventQueue->Clear();
        CheckForCompletedLoads();
        mSelectRoutes.Update();
        mMenuOptions.Update();

        if (meSubState == E_SUBSTATE_SELECTING_MAIN_OPTION ||
            meSubState == E_SUBSTATE_SELECTING_CHECKPOINT ||
            meSubState == E_SUBSTATE_SELECTING_POINT ||
            meSubState == E_SUBSTATE_SELECTING_PRESET_EVENT)
        {
            UpdateIconManager();
        }

        if (meSubState > E_SUBSTATE_LOADING_COMPONENTS)
        {
            mHelpBar.Update(mpGuiCache->GetTime());
        }

        if (mMainMapComponent.IsZooming())
        {
            PlaceCursorOnLandmark();
        }

        if (mpGuiCache->GetGuiTracker()->IsRouteInfoAvailable() && mbWaitingForRoute)
        {
            char lacString[64];   // DWARF cpp:327
            CgsCore::SPrintf(lacString, sizeof(lacString), "%f", mpGuiCache->GetGuiTracker()->GetRouteDistance());
            mpStateInterface->GetLanguageManager()->FormatAndAddText(
                "$ONLINE_SELECT_ROUTE_DISTANCE_VALUE" + 1, "%1",
                CgsLanguage::LanguageManager::E_FORMAT_TEXT, 1,
                lacString, CgsLanguage::LanguageManager::E_FORMAT_LARGE_DISTANCE);

            // DWARF cpp:328 lfTimeToRace and rw::math::fpu::Round<float> with its two __fsel. ARTIST @0x824B04EC..0x824B0534
            // reads the distance a second time (GetRouteDistance is called again at 0x824B04C0), then two single-precision
            // fused multiply-adds (0.03f / 2.5f, then 0.2f / the 0.5f Round adds) and Floor's signed-2^52 fsel sequence,
            // and multiplies by KF_SECONDS_ROUND_VALUE (5.0f, 0x8205FB78).
            const f32 lfTimeToRace =
                rw::math::fpu::Round((mpGuiCache->GetGuiTracker()->GetRouteDistance() * 0.03f + 2.5f) * 0.2f) *
                KF_SECONDS_ROUND_VALUE;
            CgsCore::SPrintf(lacString, sizeof(lacString), "%f", lfTimeToRace);
            mpStateInterface->GetLanguageManager()->FormatAndAddText(
                "$ONLINE_SELECT_ROUTE_TIME_VALUE" + 1, "%1",
                CgsLanguage::LanguageManager::E_FORMAT_TEXT, 1,
                lacString, CgsLanguage::LanguageManager::E_FORMAT_MINUTES_SECONDS);
            mTimeValue.SetText("$ONLINE_SELECT_ROUTE_TIME_VALUE");
            mDistanceValue.SetText("$ONLINE_SELECT_ROUTE_DISTANCE_VALUE");
            mbWaitingForRoute = false;
        }

        mCursor.Update();
    }

    // ARTIST @0x8249DDA8. Resources first, then wait for all registered components; only
    // after the cache is complete does the route UI install its screen and highlight row.
    void OnlineSelectRoute::CheckForCompletedLoads()
    {
        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 451);
        if (meSubState == E_SUBSTATE_LOADING_SCREEN)
        {
            const bool lbAllResourcesLoaded = mpGuiCache->EnsureResourcesAreLoaded(   // DWARF cpp:428
                maResourceTuplesToLoad, static_cast<u32>(miNumResourcesToLoad));
            if (lbAllResourcesLoaded)
            {
                mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_ONLINE_SELECT_ROUTE], 3);
                meSubState = E_SUBSTATE_LOADING_COMPONENTS;
            }
            return;
        }

        if (meSubState == E_SUBSTATE_LOADING_COMPONENTS && mpGuiCache &&
            mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
        {
            // ARTIST 8249DE80/84 stores one into the payload's show byte.
            GuiEventShowHideSatNav lShowMainMap;
            lShowMainMap.Construct(GuiEventShowHideSatNav::E_MAPTYPE_MAIN, true, 0.0f);
            mpStateInterface->OutputViewState(lShowMainMap);
            mpStateInterface->OutputInternalState(lShowMainMap);
            mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
            mCursor.SetActive();
            mHelpBar.SetupComponent();

            const GuiEventNetworkGameParams* lpParams =
                mpGuiCache->GetOnlineGameModeOptions();
            mSelectRoutes.Setup(lpParams, mpGuiCache);
            ShowMainMenu();

            // ARTIST 0x8249DEF4..0x8249DF38: the road-rage test and the round test are one condition (the
            // mode compare is repeated after the plain round test fails), one HighlightId call.
            if ((mpGuiCache->GetOnlineGameMode() != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE &&
                 mSelectRoutes.GetCurrentRound() < mpGuiCache->GetOnlineGameModeOptions()->miNumRounds - 1) ||
                (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE &&
                 mSelectRoutes.GetCurrentRound() < mpGuiCache->GetOnlineGameModeOptions()->miNumRounds - 2))
            {
                mMenuOptions.HighlightId(E_MAIN_MENU_OPTION_NEXT);
            }
            else
            {
                mMenuOptions.HighlightId(E_MAIN_MENU_OPTION_FINISHED);
            }
        }
    }

    void OnlineSelectRoute::HandleGuiCacheEvent(const CgsModule::Event* lpEvent)
    {
        const GuiEventCache* lpCacheEvent = static_cast<const GuiEventCache*>(lpEvent);
        CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer, "Invalid cache in HandleGuiCacheEvent::Update", CGS_ARTIST_FILE, 1400);
        if (mpGuiCache == 0)
        {
            mpGuiCache = lpCacheEvent->mpCachePointer;
            CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 1405);
            mpIconManager = mpGuiCache->GetMapIconManager();
            CGS_ASSERT_AT(mpIconManager, "mpIconManager", CGS_ARTIST_FILE, 1408);

            if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
            {
                *CgsDev::Log::gpDebugPrint
                    << "MAPICONMANAGER: OnlineSelectRoute is calling SetOwnerParameters with OwnerID "
                    << static_cast<s32>(mIconManagerOwnerId) << ".\n";
            }
            mIconManagerOwnerId = mpIconManager->SetOwnerParameters(
                mpStateInterface, "SatNavIcon", MapIconManager::KI_MAX_CRASHNAV_MAP_ICONS,
                mIconManagerOwnerId, false, false, false,
                GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT, 0);
            mpIconManager->mbRotateSatNav = false;
            mpIconManager->meIconSizeMode = MapIconManager::E_ICONSIZE_LARGE;
            mpIconManager->mbShowingOnlineRoute = true;
            mpIconManager->SetIconsVisible(true);

            mSelectRoutes.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
            mMenuOptions.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
            mHelpBar.AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mpGuiCache);
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mCurrentRoundDisplay.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mEventNameValue.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mTimeValue.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mDistanceValue.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mTitleText.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mCheckpointMenuAnimator.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mCursorAnimator.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mInfoBackgroundAnimator.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mDistanceAnimator.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mTimeAnimator.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mEventNameAnimator.GetName());
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mCursor.GetName());

            // ARTIST fmuls/fctidz/stfiwx/lwz: the float converts straight to a 32-bit unsigned seed (DWARF lists
            // no local between GetTime and SetSeed); SetSeed takes the u64 (DWARF CgsRandom.h:42).
            mRandom.SetSeed(static_cast<u32>(mpGuiCache->GetTime() * 100.0f));
        }
    }

    void OnlineSelectRoute::HandleInGameEvent(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0,
    "Invalid event sent to OnlineSelectRoute::HandleInGameEvent", CGS_ARTIST_FILE, 1360);
        CGS_ASSERT_AT(lpEvent != 0, "lpInGameEvent", CGS_ARTIST_FILE, 1362);

        GuiOverlayWaitFinishRequest lRequest;
        lRequest.Construct("CNOnlEntGame");
        mpStateInterface->OutputGuiEvent(lRequest);
        SendStateEvent("ADVANCE");
    }

    void OnlineSelectRoute::HandleInGameFailedEvent(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0, "Invalid event sent to OnlineSelectRoute::HandleInGameEvent", CGS_ARTIST_FILE, 1384);

        SendStateEvent("GO_BACK");
    }

    void OnlineSelectRoute::SetupNormalRoute()
    {
        // DWARF cpp:572..:576: lpEvent, liRoundNumber, liLandmarkIndex, laLandmarks[16], lpGameOptions. The
        // checkpoint count is no local: ARTIST re-reads it for the assert, the loop test and the Construct
        // argument (0x8248D480 / 0x8248D4AC / 0x8248D4C4).
        const OnlineModeEvent* lpEvent;
        s32 liRoundNumber;
        s32 liLandmarkIndex;
        BrnGameState::LandmarkIndex laLandmarks[16];
        GuiEventNetworkGameParams* lpGameOptions;

        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 599);

        lpGameOptions = mpGuiCache->GetOnlineGameModeOptions();
        for (liRoundNumber = 0; liRoundNumber < mpGuiCache->GetOnlineGameModeOptions()->miNumRounds; ++liRoundNumber)
        {
            lpEvent = mpGuiCache->GetPresetEvent(
                static_cast<s32>(mSelectRoutes.GetStartPointEventIndex(liRoundNumber)));

            CGS_ASSERT_AT(mSelectRoutes.GetNumberCheckpoints(liRoundNumber) <= 17,
                       "mSelectRoutes.GetNumberCheckpoints( liRoundNumber ) <= "
                       "(KI_MAX_LANDMARKS_IN_MODE+1)", CGS_ARTIST_FILE, 607);

            for (liLandmarkIndex = 1; liLandmarkIndex < mSelectRoutes.GetNumberCheckpoints(liRoundNumber); ++liLandmarkIndex)
            {
                laLandmarks[liLandmarkIndex - 1] =
                    mSelectRoutes.GetCheckpointLandmark(liRoundNumber, liLandmarkIndex);
            }

            lpGameOptions->maEvents[liRoundNumber].Construct(
                lpEvent->GetEventID(),
                mSelectRoutes.GetStartLightTriggerID(liRoundNumber),
                laLandmarks, mSelectRoutes.GetNumberCheckpoints(liRoundNumber) - 1);
        }
    }

    void OnlineSelectRoute::HandleControllerInput(const CgsGui::GuiEventControllerInputPressed* lpControllerEvent)
    {
        CGS_ASSERT_STREAM_AT(lpControllerEvent != 0, "Invalid event sent to OnlineSelectRoute::HandleControllerInput", CGS_ARTIST_FILE, 517);


        switch (meSubState)
        {
        case E_SUBSTATE_SELECTING_MAIN_OPTION:
            HandleControllerInputSelectMainOption(lpControllerEvent);
            break;
        case E_SUBSTATE_SELECTING_CHECKPOINT:
            HandleControllerInputSelectCheckpoint(lpControllerEvent);
            break;
        case E_SUBSTATE_SELECTING_POINT:
            HandleControllerInputSelectPoint(lpControllerEvent);
            break;
        case E_SUBSTATE_SELECTING_PRESET_EVENT:
            HandleControllerInputSelectPresetEvent(lpControllerEvent);
            break;
        default:
            break;
        }
    }

    void OnlineSelectRoute::HandleControllerInputSelectMainOption(const CgsGui::GuiEventControllerInputPressed* lpControllerEvent)
    {
        CGS_ASSERT_STREAM_AT(lpControllerEvent != 0,
    "Invalid event sent to OnlineSelectRoute::HandleControllerInputSelectMainOption", CGS_ARTIST_FILE, 627);

        // ARTIST lays the arms out SELECT, CANCEL, UP, DOWN (jump table 0x824A9228; the table's own order is by value).
        switch (lpControllerEvent->miButtonId)
        {
        case E_GAMEINPUTACTIONS_GUI_SELECT:
        {
            // The highlighted id is the 64-bit SelectableGroup value: ARTIST range-checks it at 64 bits
            // (cmpldi 3 @0x824A9258), then again after the truncation to the jump table (0x824A9264).
            switch (mMenuOptions.GetHighlightedId())
            {
            case E_MAIN_MENU_OPTION_NEXT:
            {
                if (mpGuiCache->GetGuiTracker()->IsRouteInfoAvailable() &&
                    mpGuiCache->GetGuiTracker()->GetRouteDistance() < SelectRoutes::KF_MIN_ROUTE_DISTANCE)
                {
                    DisplayTooShortRouteMessage();
                }
                else if (mSelectRoutes.GetCurrentRound() < mpGuiCache->GetOnlineGameModeOptions()->miNumRounds - 1)
                {
                    SelectRound(E_SELECT_ROUND_FORWARDS);
                }
                else
                {
                    SetupNormalRoute();
                    SendStateEvent("ADVANCE");
                }
                break;
            }

            case E_MAIN_MENU_OPTION_EDIT:
                ShowSelectCheckpointMenu();
                break;

            case E_MAIN_MENU_OPTION_FINISHED:
            {
                if (mpGuiCache->GetGuiTracker()->IsRouteInfoAvailable() &&
                    mpGuiCache->GetGuiTracker()->GetRouteDistance() < SelectRoutes::KF_MIN_ROUTE_DISTANCE)
                {
                    DisplayTooShortRouteMessage();
                }
                else
                {
                    SetupNormalRoute();
                    SendStateEvent("ADVANCE");
                }
                break;
            }

            case E_MAIN_MENU_OPTION_PRESET:
                ShowPresetEvents();
                break;

            default:
                CGS_FAIL_AT("Unknown menu option\n", CGS_ARTIST_FILE, 690);
                break;
            }

            {
                GuiAudioTriggerEvent lAudioTrigger;
                lAudioTrigger.Construct(7, "", "Accept", "");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
            }
            break;
        }

        case E_GAMEINPUTACTIONS_GUI_CANCEL:
            if (mSelectRoutes.GetCurrentRound() > 0)
                SelectRound(E_SELECT_ROUND_BACKWARDS);
            else
                SendStateEvent("GO_BACK");
            {
                GuiAudioTriggerEvent lAudioTrigger;
                lAudioTrigger.Construct(7, "", "GO_BACK", "");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_UP:
            if (mMenuOptions.HighlightPrevious())
            {
                GuiAudioTriggerEvent lAudioTrigger;
                lAudioTrigger.Construct(7, "", "MenuToggleDefault", "");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_DOWN:
            if (mMenuOptions.HighlightNext())
            {
                GuiAudioTriggerEvent lAudioTrigger;
                lAudioTrigger.Construct(7, "", "MenuToggleDefault", "");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
            }
            break;

        default:
            break;
        }
    }

    void OnlineSelectRoute::HandleControllerInputSelectCheckpoint(const CgsGui::GuiEventControllerInputPressed* lpControllerEvent)
    {
        CGS_ASSERT_STREAM_AT(lpControllerEvent != 0,
    "Invalid event sent to OnlineSelectRoute::HandleControllerInputSelectCheckpoint", CGS_ARTIST_FILE, 764);
        if (lpControllerEvent->miButtonId != E_GAMEINPUTACTIONS_GUI_CANCEL)
        {
            UpdateAfterToggleChange(mSelectRoutes.HandleControllerInput(lpControllerEvent));
        }
        else
        {
            ShowMainMenu();
        }
    }

    void OnlineSelectRoute::HandleControllerInputSelectPoint(const CgsGui::GuiEventControllerInputPressed* lpControllerEvent)
    {
        CGS_ASSERT_STREAM_AT(lpControllerEvent != 0,
    "Invalid event sent to OnlineSelectRoute::HandleControllerInputSelectPoint", CGS_ARTIST_FILE, 795);
        // ARTIST: a jump table over the button id (0x8249E014), arms laid out SELECT, CANCEL, LEFT, RIGHT, UP, DOWN.
        switch (lpControllerEvent->miButtonId)
        {
        case E_GAMEINPUTACTIONS_GUI_SELECT:
        {
            mbRouteEdited = true;
            mpGuiCache->GetMapIconManager()->SetUseEventIcons(GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT,
                                                                   mpStateInterface, KF_EVENT_ICON_FADE_TIME, 0, 0);

            if (mbEditingNewCheckpoint)
            {
                // DWARF cpp:786 / :787.
                const s32 liNumberCheckpoints = mSelectRoutes.GetNumberCheckpoints(mSelectRoutes.GetCurrentRound());
                const s32 liSelectedCheckpoint = mSelectRoutes.GetCurrentlySelectedCheckpointIndex();
                if ((mpGuiCache->GetOnlineGameMode() ==
                         BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN &&
                     liSelectedCheckpoint == liNumberCheckpoints - 1) ||
                    (mpGuiCache->GetOnlineGameMode() !=
                         BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN &&
                     ((liSelectedCheckpoint == liNumberCheckpoints - 1 && liNumberCheckpoints == 17) ||
                      (liSelectedCheckpoint == liNumberCheckpoints - 2 && liNumberCheckpoints < 17))))
                {
                    mSelectRoutes.HighlightAddCheckpoint();
                }
            }

            {
                GuiAudioTriggerEvent lAudioTrigger;   // DWARF cpp:806
                lAudioTrigger.Construct(7, "", "CodePlaceCheckpoint", "");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
            }
            ShowSelectCheckpointMenu();
            break;
        }

        case E_GAMEINPUTACTIONS_GUI_CANCEL:
        {
            if (mbEditingNewCheckpoint)
            {
                mSelectRoutes.RemoveLastCheckpoint();
            }
            else if (mSelectRoutes.GetCurrentlySelectedCheckpointIndex() == 0)
            {
                // DWARF lLightTriggerID (BrnOnlineSelectRoute.cpp:822): muSavedCheckpointId holds the
                // start point's handle here (a landmark index for every other checkpoint).
                BrnTraffic::LightTriggerId lLightTriggerID;
                lLightTriggerID.SetID(muSavedCheckpointId);
                mSelectRoutes.SetStartLightTriggerID(mSelectRoutes.GetCurrentRound(),
                                                     lLightTriggerID);
            }
            else
            {
                mSelectRoutes.SetCurrentlySelectedCheckpointLandmark(
                    mSelectRoutes.GetCurrentRound(),
                    static_cast<BrnGameState::LandmarkIndex>(muSavedCheckpointId));
            }

            {
                GuiAudioTriggerEvent lAudioTrigger;   // DWARF cpp:832
                lAudioTrigger.Construct(7, "", "GO_BACK", "");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
            }
            mpGuiCache->GetMapIconManager()->SetUseEventIcons(GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT,
                                                                   mpStateInterface, KF_EVENT_ICON_FADE_TIME, 0, 0);
            ShowSelectCheckpointMenu();
            break;
        }

        case E_GAMEINPUTACTIONS_GUI_DPAD_LEFT:
            if (!mMainMapComponent.IsZooming())
            {
                mCursor.SetDelta(-1.0f, 0.0f, mpGuiCache->GetTime());
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_DPAD_RIGHT:
            if (!mMainMapComponent.IsZooming())
            {
                mCursor.SetDelta(1.0f, 0.0f, mpGuiCache->GetTime());
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_DPAD_UP:
            if (!mMainMapComponent.IsZooming())
            {
                mCursor.SetDelta(0.0f, 1.0f, mpGuiCache->GetTime());
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_DPAD_DOWN:
            if (!mMainMapComponent.IsZooming())
            {
                mCursor.SetDelta(0.0f, -1.0f, mpGuiCache->GetTime());
            }
            break;

        default:
            break;
        }
    }

    void OnlineSelectRoute::HandleControllerInputSelectPresetEvent(const CgsGui::GuiEventControllerInputPressed* lpControllerEvent)
    {
        CGS_ASSERT_STREAM_AT(lpControllerEvent != 0,
    "Invalid event sent to OnlineSelectRoute::HandleControllerInputSelectPresetEvent", CGS_ARTIST_FILE, 945);
        // ARTIST: a jump table over the button id (0x8249E38C), arms laid out SELECT, CANCEL, LEFT, RIGHT, UP, DOWN.
        switch (lpControllerEvent->miButtonId)
        {
        case E_GAMEINPUTACTIONS_GUI_SELECT:
        {
            mpGuiCache->GetMapIconManager()->SetUseEventIcons(GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT,
                                                              mpStateInterface, KF_EVENT_ICON_FADE_TIME, 0, 0);
            mSelectRoutes.SetRouteFromPresetEvent(static_cast<s32>(muCurrentPresetEventID));
            {
                GuiAudioTriggerEvent lAudioTrigger;   // DWARF cpp:946
                lAudioTrigger.Construct(7, "", "CodePlaceCheckpoint", "");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
            }
            ShowMainMenu();
            break;
        }

        case E_GAMEINPUTACTIONS_GUI_CANCEL:
        {
            mpGuiCache->GetMapIconManager()->SetUseEventIcons(GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT,
                                                              mpStateInterface, KF_EVENT_ICON_FADE_TIME, 0, 0);
            ShowMainMenu();
            {
                GuiAudioTriggerEvent lAudioTrigger;   // DWARF cpp:933
                lAudioTrigger.Construct(7, "", "GO_BACK", "");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
            }
            break;
        }

        case E_GAMEINPUTACTIONS_GUI_DPAD_LEFT:
            if (!mMainMapComponent.IsZooming())
            {
                mCursor.SetDelta(-1.0f, 0.0f, mpGuiCache->GetTime());
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_DPAD_RIGHT:
            if (!mMainMapComponent.IsZooming())
            {
                mCursor.SetDelta(1.0f, 0.0f, mpGuiCache->GetTime());
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_DPAD_UP:
            if (!mMainMapComponent.IsZooming())
            {
                mCursor.SetDelta(0.0f, 1.0f, mpGuiCache->GetTime());
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_DPAD_DOWN:
            if (!mMainMapComponent.IsZooming())
            {
                mCursor.SetDelta(0.0f, -1.0f, mpGuiCache->GetTime());
            }
            break;

        default:
            break;
        }
    }

    void OnlineSelectRoute::ShowMainMenu()
    {
        // DWARF cpp:1700..:1703: liIndex, liNumOptions, lpMenuOptions, lbSnapHelp. ARTIST takes the
        // old-sub-state test before it stores the new state (0x82492EA4..0x82492EC0: meSubState
        // loaded, decremented, the state stored, the bool formed from the loaded value) and hands it
        // to SetupHelpBar last (0x82493194 `mr r4, r25`).
        s32 liIndex;
        s32 liNumOptions;
        const MenuOptions* lpMenuOptions;
        const bool lbSnapHelp = meSubState != E_SUBSTATE_LOADING_COMPONENTS;
        meSubState = E_SUBSTATE_SELECTING_MAIN_OPTION;
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 1733);

        // ARTIST lays the not-last-round arm first (0x82492F38) and tests the round count with the
        // `<` forms (0x82492F18 blt / 0x82492F34 bge to the last-round arm 0x82492F80); the mode
        // is compared 14 / 12 / 17 into a materialised bool (GsmIO::IsOnlineStuntRun) in each arm.
        if ((mpGuiCache->GetOnlineGameMode() != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE &&
             mSelectRoutes.GetCurrentRound() < mpGuiCache->GetOnlineGameModeOptions()->miNumRounds - 1) ||
            (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE &&
             mSelectRoutes.GetCurrentRound() < mpGuiCache->GetOnlineGameModeOptions()->miNumRounds - 2))
        {
            if (BrnGameState::GameStateModuleIO::IsOnlineStuntRun(mpGuiCache->GetOnlineGameMode()))
            {
                lpMenuOptions = KA_SPECIAL_MENU_OPTIONS;
                liNumOptions = 3;
            }
            else
            {
                lpMenuOptions = KA_MENU_OPTIONS;
                liNumOptions = 4;
            }
        }
        else
        {
            if (BrnGameState::GameStateModuleIO::IsOnlineStuntRun(mpGuiCache->GetOnlineGameMode()))
            {
                lpMenuOptions = KA_SPECIAL_FINAL_MENU_OPTIONS;
                liNumOptions = 2;
            }
            else
            {
                lpMenuOptions = KA_FINAL_MENU_OPTIONS;
                liNumOptions = 3;
            }
        }

        mMenuOptions.SetupMenu(liNumOptions, false);
        for (liIndex = 0; liIndex < liNumOptions; ++liIndex)
        {
            mMenuOptions.SetText(liIndex, lpMenuOptions[liIndex].mpcText);
            mMenuOptions.SetId(liIndex, static_cast<u64>(lpMenuOptions[liIndex].meMenuOption));
        }

        mSelectRoutes.Hide();
        mCursor.SetInactive();
        mCheckpointMenuAnimator.AddOutputAptViewState(
            "apt_Transition", KPC_ANIMATION_STATES[0], false);
        mCursorAnimator.AddOutputAptViewState(
            "apt_Transition", KPC_ANIMATION_STATES[1], false);
        mEventNameAnimator.AddOutputAptViewState(
            "apt_Transition", KPC_ANIMATION_STATES[1], false);

        // ARTIST re-reads the mode (0x82493074) and duplicates the first two posts into each arm
        // (0x824930B4.. / 0x824930D8..); no state pointer is held across them.
        if (BrnGameState::GameStateModuleIO::IsOnlineStuntRun(mpGuiCache->GetOnlineGameMode()))
        {
            mInfoBackgroundAnimator.AddOutputAptViewState("apt_Transition", KPC_ANIMATION_STATES[1], false);
            mDistanceAnimator.AddOutputAptViewState("apt_Transition", KPC_ANIMATION_STATES[1], false);
            mTimeAnimator.AddOutputAptViewState("apt_Transition", KPC_ANIMATION_STATES[1], false);
        }
        else
        {
            mInfoBackgroundAnimator.AddOutputAptViewState("apt_Transition", KPC_ANIMATION_STATES[0], false);
            mDistanceAnimator.AddOutputAptViewState("apt_Transition", KPC_ANIMATION_STATES[0], false);
            mTimeAnimator.AddOutputAptViewState("apt_Transition", KPC_ANIMATION_STATES[0], false);
        }

        mMainMapComponent.SetActive(false);
        mTitleText.SetText("$CN_TITLE_SELECT_ROUTE");
        if (mpIconManager != 0)
            mpIconManager->mbIsActive = false;

        if (mpGuiCache != 0 && meSubState > E_SUBSTATE_LOADING_COMPONENTS)
        {
            const f32 lfZoomFactor = CalculateZoomFactor();
            mMainMapComponent.SetZoom(MainMapComponent::E_ZOOMFACTOR_CUSTOM,
                                      lfZoomFactor, false);
        }
        else
        {
            mMainMapComponent.SetZoom(MainMapComponent::E_ZOOMFACTOR_LOW, 0.0f, false);
        }

        PlaceCursorOnLandmark();
        SetActiveLandmarks();
        DisplayCurrentRound();
        SetupHelpBar(lbSnapHelp);
    }

    void OnlineSelectRoute::ShowSelectCheckpointMenu()
    {
        if (meSubState == E_SUBSTATE_SELECTING_MAIN_OPTION)
            mSelectRoutes.Show();

        meSubState = E_SUBSTATE_SELECTING_CHECKPOINT;
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 1830 /* ARTIST 0x824931F8 */);
        mMenuOptions.Clear();
        mCursor.SetActive();
        mbEditingNewCheckpoint = false;

        mCheckpointMenuAnimator.AddOutputAptViewState(
            "apt_Transition", KPC_ANIMATION_STATES[0], false);
        mCursorAnimator.AddOutputAptViewState(
            "apt_Transition", KPC_ANIMATION_STATES[1], false);
        mEventNameAnimator.AddOutputAptViewState(
            "apt_Transition", KPC_ANIMATION_STATES[1], false);

        mMainMapComponent.SetActive(false);
        mTitleText.SetText("$CN_TITLE_EDIT_ROUTE");
        if (mpIconManager != 0)
            mpIconManager->mbIsActive = false;

        if (mpGuiCache != 0 && meSubState > E_SUBSTATE_LOADING_COMPONENTS)
        {
            const f32 lfZoomFactor = CalculateZoomFactor();
            mMainMapComponent.SetZoom(MainMapComponent::E_ZOOMFACTOR_CUSTOM,
                                      lfZoomFactor, false);
        }
        else
        {
            mMainMapComponent.SetZoom(MainMapComponent::E_ZOOMFACTOR_LOW, 0.0f, false);
        }

        PlaceCursorOnLandmark();
        SetActiveLandmarks();
        DisplayCurrentRound();
        SetupHelpBar(true);
    }

    void OnlineSelectRoute::ShowPresetEvents()
    {
        meSubState = E_SUBSTATE_SELECTING_PRESET_EVENT;
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 1872 /* ARTIST 0x82493344 */);

        // The cache's manager (ARTIST 0x8249334C..0x82493368: mpGuiCache reloaded, +0x4060).
        mpGuiCache->GetMapIconManager()->SetUseEventIcons(
            GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_EVENT_PRESETS,
            mpStateInterface, KF_EVENT_ICON_FADE_TIME, 0, 0);

        // DWARF lists no locals here: the preset id and the zoom factor are used in place (ARTIST
        // forms &mMainMapComponent before the CalculateZoomFactor call, 0x82493390).
        muCurrentPresetEventID = mpGuiCache->GetPresetEvent(
            mSelectRoutes.GetStartPointEventIndex(mSelectRoutes.GetCurrentRound()))->GetEventID();
        mMainMapComponent.SetZoom(MainMapComponent::E_ZOOMFACTOR_CUSTOM, CalculateZoomFactor(), false);
        mCursor.SetActive();
        mbEditingNewCheckpoint = false;
        mCheckpointMenuAnimator.AddOutputAptViewState(
            "apt_Transition", KPC_ANIMATION_STATES[1], false);
        mCursorAnimator.AddOutputAptViewState(
            "apt_Transition", KPC_ANIMATION_STATES[0], false);
        mEventNameAnimator.AddOutputAptViewState(
            "apt_Transition", KPC_ANIMATION_STATES[0], false);

        // GsmIO::IsOnlineStuntRun, inlined as its materialised bool (14, 12, 17; 0x82493420..40).
        if (BrnGameState::GameStateModuleIO::IsOnlineStuntRun(
                static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(mpGuiCache->GetOnlineGameMode())))
        {
            mInfoBackgroundAnimator.AddOutputAptViewState("apt_Transition", KPC_ANIMATION_STATES[2], false);
        }
        else
        {
            mInfoBackgroundAnimator.AddOutputAptViewState("apt_Transition", KPC_ANIMATION_STATES[0], false);
        }
        mMainMapComponent.SetActive(true);
        if (mpIconManager != 0)
            mpIconManager->mbIsActive = true;

        if (mpGuiCache != 0 && meSubState > E_SUBSTATE_LOADING_COMPONENTS)
        {
            mMainMapComponent.SetZoom(MainMapComponent::E_ZOOMFACTOR_CUSTOM, CalculateZoomFactor(), false);
        }
        else
        {
            mMainMapComponent.SetZoom(MainMapComponent::E_ZOOMFACTOR_LOW, 0.0f, false);
        }
        PlaceCursorOnLandmark();
        SetActiveLandmarks();
        SetupHelpBar(true);
        DisplayEventName();
    }

    void OnlineSelectRoute::SetupPreSetRaceToggle()
    {
        if (mpGuiCache != 0 && meSubState > E_SUBSTATE_LOADING_COMPONENTS)
        {
            const f32 lfZoomFactor = CalculateZoomFactor();
            mMainMapComponent.SetZoom(MainMapComponent::E_ZOOMFACTOR_CUSTOM,
                                      lfZoomFactor, false);
        }
        else
        {
            mMainMapComponent.SetZoom(MainMapComponent::E_ZOOMFACTOR_LOW, 0.0f, false);
        }
        PlaceCursorOnLandmark();
    }

    void OnlineSelectRoute::SelectRound(ESelectRound leSelectRound)
    {
        s32 liOffset = 0;   // DWARF cpp:2245
        switch (leSelectRound)
        {
        case E_SELECT_ROUND_FORWARDS:
            liOffset = mpGuiCache->GetOnlineGameMode() ==
                           BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE ? 2 : 1;
            break;

        case E_SELECT_ROUND_BACKWARDS:
            liOffset = mpGuiCache->GetOnlineGameMode() ==
                           BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE ? -2 : -1;
            break;

        default:
            CGS_FAIL_STREAM_AT("Invalid select round value of " << leSelectRound << "\n", CGS_ARTIST_FILE, 2342);
            break;
        }

        // DWARF lists only liOffset (cpp:2245): the new round is not held in a local.
        mSelectRoutes.SetCurrentRound(mSelectRoutes.GetCurrentRound() + liOffset);
        SetupHelpBar(true);

        if (mpGuiCache != 0 && meSubState > E_SUBSTATE_LOADING_COMPONENTS)
        {
            mMainMapComponent.SetZoom(MainMapComponent::E_ZOOMFACTOR_CUSTOM,
                                      CalculateZoomFactor(), false);
        }
        else
        {
            mMainMapComponent.SetZoom(MainMapComponent::E_ZOOMFACTOR_LOW, 0.0f, false);
        }

        PlaceCursorOnLandmark();
        SetActiveLandmarks();
        DisplayCurrentRound();
        ShowMainMenu();

        if ((mpGuiCache->GetOnlineGameMode() != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE &&
             mSelectRoutes.GetCurrentRound() < mpGuiCache->GetOnlineGameModeOptions()->miNumRounds - 1) ||
            (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE &&
             mSelectRoutes.GetCurrentRound() < mpGuiCache->GetOnlineGameModeOptions()->miNumRounds - 2))
        {
            mMenuOptions.HighlightId(E_MAIN_MENU_OPTION_NEXT);
        }
        else
        {
            mMenuOptions.HighlightId(E_MAIN_MENU_OPTION_FINISHED);
        }
    }

    void OnlineSelectRoute::SetupHelpBar(bool lbSnap)
    {
        // DWARF cpp:1439..:1444: lapcHelpBarText[7], laButtons[7], leMenuItemType, liIndex, liHelpBarItemCount.
        // ARTIST asserts the cache (0x5B5), derives the menu item type before it looks at the sub-state
        // (0x824860B8..0x824860E0) and dispatches the sub-state through a jump table (0x8248610C); the
        // checkpoint count is read in place per arm, and `lbSnap` is not used.
        (void)lbSnap;
        const char* lapcHelpBarText[7];
        ButtonIconComponent::EPadButton laButtons[7];
        SelectRoutes::EMenuItemType leMenuItemType;
        s32 liIndex;
        s32 liHelpBarItemCount;

        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 1461);
        liHelpBarItemCount = 0;
        leMenuItemType = mSelectRoutes.GetCurrentMenuItemType();

        switch (meSubState)
        {
        case E_SUBSTATE_SELECTING_MAIN_OPTION:
        {
            lapcHelpBarText[0] = "$CAPS_BUTTON_SELECT";
            laButtons[0] = static_cast<ButtonIconComponent::EPadButton>(4);
            lapcHelpBarText[1] = "$CAPS_BUTTON_BACK_UP";
            laButtons[1] = static_cast<ButtonIconComponent::EPadButton>(5);
            liHelpBarItemCount = 2;
            break;
        }

        case E_SUBSTATE_SELECTING_CHECKPOINT:
        {
            switch (leMenuItemType)
            {
            case SelectRoutes::E_MENU_ITEM_TYPE_START_POINT:
                lapcHelpBarText[liHelpBarItemCount] = "$CAPS_BUTTON_EDIT";
                laButtons[liHelpBarItemCount++] = static_cast<ButtonIconComponent::EPadButton>(4);
                if (mSelectRoutes.GetNumberCheckpoints(mSelectRoutes.GetCurrentRound()) < 17)
                {
                    lapcHelpBarText[liHelpBarItemCount] = "$CAPS_BUTTON_ADD_CHECKPOINT";
                    laButtons[liHelpBarItemCount++] = static_cast<ButtonIconComponent::EPadButton>(11);
                }
                lapcHelpBarText[liHelpBarItemCount] = "$CAPS_BUTTON_RANDOMIZE";
                laButtons[liHelpBarItemCount++] = static_cast<ButtonIconComponent::EPadButton>(6);
                break;

            case SelectRoutes::E_MENU_ITEM_TYPE_CHECKPOINT:
                lapcHelpBarText[liHelpBarItemCount] = "$CAPS_BUTTON_EDIT";
                laButtons[liHelpBarItemCount++] = static_cast<ButtonIconComponent::EPadButton>(4);
                if (mSelectRoutes.GetNumberCheckpoints(mSelectRoutes.GetCurrentRound()) < 17)
                {
                    lapcHelpBarText[liHelpBarItemCount] = "$CAPS_BUTTON_ADD_CHECKPOINT";
                    laButtons[liHelpBarItemCount++] = static_cast<ButtonIconComponent::EPadButton>(11);
                }
                lapcHelpBarText[liHelpBarItemCount] = "$CAPS_BUTTON_DELETE_CHECKPOINT";
                laButtons[liHelpBarItemCount++] = static_cast<ButtonIconComponent::EPadButton>(7);
                lapcHelpBarText[liHelpBarItemCount] = "$CAPS_BUTTON_RANDOMIZE";
                laButtons[liHelpBarItemCount++] = static_cast<ButtonIconComponent::EPadButton>(6);
                break;

            case SelectRoutes::E_MENU_ITEM_TYPE_ADD_CHECKPOINT:
                lapcHelpBarText[liHelpBarItemCount] = "$CAPS_BUTTON_ADD";
                laButtons[liHelpBarItemCount++] = static_cast<ButtonIconComponent::EPadButton>(4);
                if (mSelectRoutes.GetNumberCheckpoints(mSelectRoutes.GetCurrentRound()) < 17)
                {
                    lapcHelpBarText[liHelpBarItemCount] = "$CAPS_BUTTON_ADD_CHECKPOINT";
                    laButtons[liHelpBarItemCount++] = static_cast<ButtonIconComponent::EPadButton>(11);
                }
                break;

            case SelectRoutes::E_MENU_ITEM_TYPE_FINISH_POINT:
                lapcHelpBarText[liHelpBarItemCount] = "$CAPS_BUTTON_EDIT";
                laButtons[liHelpBarItemCount++] = static_cast<ButtonIconComponent::EPadButton>(4);
                lapcHelpBarText[liHelpBarItemCount] = "$CAPS_BUTTON_RANDOMIZE";
                laButtons[liHelpBarItemCount++] = static_cast<ButtonIconComponent::EPadButton>(6);
                break;

            case SelectRoutes::E_MENU_ITEM_TYPE_DONE:
                lapcHelpBarText[liHelpBarItemCount] = "$CAPS_BUTTON_SELECT";
                laButtons[liHelpBarItemCount++] = static_cast<ButtonIconComponent::EPadButton>(4);
                break;

            default:
                CGS_FAIL_STREAM_AT("Unhandled menu item type of " << leMenuItemType << "\n", CGS_ARTIST_FILE, 1569);
                break;
            }

            lapcHelpBarText[liHelpBarItemCount] = "$CAPS_BUTTON_BACK_UP";
            laButtons[liHelpBarItemCount++] = static_cast<ButtonIconComponent::EPadButton>(5);
            break;
        }

        case E_SUBSTATE_SELECTING_POINT:
        case E_SUBSTATE_SELECTING_PRESET_EVENT:
        {
            lapcHelpBarText[0] = "$CAPS_BUTTON_PLACE";
            laButtons[0] = static_cast<ButtonIconComponent::EPadButton>(4);
            lapcHelpBarText[1] = "$CAPS_BUTTON_SCROLL";
            laButtons[1] = static_cast<ButtonIconComponent::EPadButton>(13);
            lapcHelpBarText[2] = "$CAPS_BUTTON_BACK_UP";
            laButtons[2] = static_cast<ButtonIconComponent::EPadButton>(5);
            liHelpBarItemCount = 3;
            break;
        }

        default:
            CGS_FAIL_AT("Setting helpbar when not in a valid state", CGS_ARTIST_FILE, 1615);
            break;
        }

        mHelpBar.Clear();
        for (liIndex = 0; liIndex < liHelpBarItemCount; ++liIndex)
        {
            mHelpBar.AppendHelpBarItem(
                lapcHelpBarText[liIndex], laButtons[liIndex],
                static_cast<ButtonIconComponent::EPadButton>(15));
        }
    }

    void OnlineSelectRoute::DisplayCurrentRound()
    {
        // DWARF cpp:2344: one char[3][64] local; ARTIST reads the round per use (0x82486480 /
        // 0x82486498) and fills the buffers in order (0x70 / 0xB0 / 0xF0).
        char laacFormatBuffer[3][64];

        if (mpGuiCache->GetOnlineGameMode() ==
            BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
        {
            CgsCore::SPrintf(laacFormatBuffer[0], sizeof(laacFormatBuffer[0]), "%d", mSelectRoutes.GetCurrentRound() + 1);
            CgsCore::SPrintf(laacFormatBuffer[1], sizeof(laacFormatBuffer[1]), "%d", mSelectRoutes.GetCurrentRound() + 2);
            CgsCore::SPrintf(laacFormatBuffer[2], sizeof(laacFormatBuffer[2]), "%d", mpGuiCache->GetOnlineGameModeOptions()->miNumRounds);
            mpStateInterface->GetLanguageManager()->FormatAndAddText(
                "$ONLINE_CURRENT_ROUND" + 1, "ONLINE_ROUTE_NUM_ROUNDS_RR",
                CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 3,
                laacFormatBuffer[0], CgsLanguage::LanguageManager::E_FORMAT_INTEGER,
                laacFormatBuffer[1], CgsLanguage::LanguageManager::E_FORMAT_INTEGER,
                laacFormatBuffer[2], CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
        }
        else
        {
            CgsCore::SPrintf(laacFormatBuffer[0], sizeof(laacFormatBuffer[0]), "%d", mSelectRoutes.GetCurrentRound() + 1);
            CgsCore::SPrintf(laacFormatBuffer[1], sizeof(laacFormatBuffer[1]), "%d", mpGuiCache->GetOnlineGameModeOptions()->miNumRounds);
            mpStateInterface->GetLanguageManager()->FormatAndAddText(
                "$ONLINE_CURRENT_ROUND" + 1, "ONLINE_ROUTE_NUM_ROUNDS",
                CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 2,
                laacFormatBuffer[0], CgsLanguage::LanguageManager::E_FORMAT_INTEGER,
                laacFormatBuffer[1], CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
        }
        mCurrentRoundDisplay.SetText("$ONLINE_CURRENT_ROUND");
    }

    void OnlineSelectRoute::DisplayEventName()
    {
        char lacEventName[64];
        CgsCore::SPrintf(lacEventName, sizeof(lacEventName), "EV_%d_O", muCurrentPresetEventID);
        // ARTIST formats under the '$'-prefixed id's own text past the '$' (the one literal
        // 0x8205F484 in r30, `addi r27,r30,1` @0x824866B4) and sets the field to the whole id.
        mpStateInterface->GetLanguageManager()->FormatAndAddText(
            "$ONLINE_SELECT_ROUTE_EVENT_NAME_VALUE" + 1, "%1",
            CgsLanguage::LanguageManager::E_FORMAT_TEXT, 1,
            lacEventName, CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
        mEventNameValue.SetText("$ONLINE_SELECT_ROUTE_EVENT_NAME_VALUE");
    }

    s32 OnlineSelectRoute::GetNumBoundingBoxCoords() const
    {
        if (meSubState == E_SUBSTATE_SELECTING_POINT)
        {
            const s32 liSelectedIndex = mSelectRoutes.GetCurrentlySelectedCheckpointIndex();
            if (liSelectedIndex == 0)
                return static_cast<s32>(mpGuiCache->GetNumPresetEvents());

            return mpGuiCache->GetWorldDataController()->GetTotalNumberOfLandmarks();
        }

        if (meSubState == E_SUBSTATE_SELECTING_PRESET_EVENT)
            return static_cast<s32>(mpGuiCache->GetNumPresetEvents());

        return mSelectRoutes.GetNumberCheckpoints(mSelectRoutes.GetCurrentRound());
    }

    Vector3 OnlineSelectRoute::GetZoomBoundingBoxCoord(s32 liIndex) const
    {
        // DWARF lists lLandmarkInfo twice (cpp:1936 / :1965); ARTIST gives both reads one stack slot (r1+0x60,
        // 0x8248D5A0 / 0x8248D670) and one shared tail (0x8248D680), so a single function-scope object stands in.
        GuiEventUpdateSatNav::SatNavIconInfo lLandmarkInfo;
        if (meSubState == E_SUBSTATE_SELECTING_POINT)
        {
            if (mSelectRoutes.GetCurrentlySelectedCheckpointIndex() == 0)
            {
                const OnlineModeEvent* lpPreset = mpGuiCache->GetPresetEvent(liIndex);
                const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =   // DWARF cpp:1955
                    mpGuiCache->GetEventStartInfoFromLightTriggerID(lpPreset->GetTrafficLightTriggerId());
                CGS_ASSERT_AT(lpEventStart != 0, "lpEventStart", CGS_ARTIST_FILE, 1995);
                return lpEventStart->GetPosition();
            }
            else
            {
                mpGuiCache->GetLandmarkInfoAtPositionInList(liIndex, &lLandmarkInfo);
                return Vector3(lLandmarkInfo.GetPositionLane().GetVector());
            }
        }

        if (meSubState == E_SUBSTATE_SELECTING_PRESET_EVENT)
        {
            const OnlineModeEvent* lpPreset = mpGuiCache->GetPresetEvent(liIndex);
            const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =   // DWARF cpp:1927
                mpGuiCache->GetEventStartInfoFromLightTriggerID(lpPreset->GetTrafficLightTriggerId());
            CGS_ASSERT_AT(lpEventStart != 0, "lpEventStart", CGS_ARTIST_FILE, 2012);
            return lpEventStart->GetPosition();
        }

        if (liIndex == 0)
        {
            const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart = mpGuiCache->GetEventStartInfoFromLightTriggerID(   // DWARF cpp:1944
                mSelectRoutes.GetStartLightTriggerID(mSelectRoutes.GetCurrentRound()));
            CGS_ASSERT_AT(lpEventStart != 0, "lpEventStart", CGS_ARTIST_FILE, 2023);
            return lpEventStart->GetPosition();
        }
        else
        {
            // DWARF cpp:1964 lLandmarkIndex: ARTIST reads the returned LandmarkIndex through r3 (lhz 0(r11),
            // 0x8248D678), no named copy.
            mpGuiCache->GetLandmarkInfoFromIndex(
                mSelectRoutes.GetCheckpointLandmark(mSelectRoutes.GetCurrentRound(), liIndex), &lLandmarkInfo);
            return Vector3(lLandmarkInfo.GetPositionLane().GetVector());
        }
    }

    f32 OnlineSelectRoute::CalculateZoomFactor()
    {
        // DWARF cpp:1985..:1991: liBBCoordIndex, liNumBBCoords, lv2Pos1, lBBPos1, lBBPos2. ARTIST keeps the running
        // bounds in two VMX registers (`vminfp128` / `vmaxfp128`, 0x8248F428 / 0x8248F42C) and takes the centre as
        // the sum divided by two (the reciprocal refinement, 0x8248F480..0x8248F4A4).
        s32 liBBCoordIndex;
        s32 liNumBBCoords;
        Vector2 lv2Pos1 = MapTransform::Flatten(GetZoomBoundingBoxCoord(0));
        Vector2 lBBPos1 = lv2Pos1;
        Vector2 lBBPos2 = lv2Pos1;
        liNumBBCoords = GetNumBoundingBoxCoords();
        for (liBBCoordIndex = 1; liBBCoordIndex < liNumBBCoords; ++liBBCoordIndex)
        {
            lv2Pos1 = MapTransform::Flatten(GetZoomBoundingBoxCoord(liBBCoordIndex));
            lBBPos2 = rw::math::vpu::Max(lBBPos2, lv2Pos1);
            lBBPos1 = rw::math::vpu::Min(lBBPos1, lv2Pos1);
        }

        lv2Pos1 = lBBPos2 + lBBPos1;
        lv2Pos1 /= 2.0f;
        mMainMapComponent.SetDesiredWorldCentre(lv2Pos1);

        return MapTransform::CalculateZoomFactor(lBBPos1, lBBPos2,
                                                 K_MAP_LONG_DISPLAY_RECT,
                                                 KF_ASPECTRATIO_WIDESCREEN);
    }

    void OnlineSelectRoute::PlaceCursorOnLandmark()
    {
        if (mpGuiCache == 0)
            return;

        // DWARF cpp:2078 leMenuType; each arm holds its own lv2LandmarkPosInScreenSpace (:2092 / :2108 / the preset
        // arm's): the world position is flattened, then carried from the main map's world rect into the view rect
        // composed with the device space (ARTIST 0x8248F598..0x8248F81C: view matrix, its product with the device
        // space, the world matrix, then the two-matrix Transform).
        switch (meSubState)
        {
        case E_SUBSTATE_SELECTING_CHECKPOINT:
        case E_SUBSTATE_SELECTING_POINT:
        {
            const SelectRoutes::EMenuItemType leMenuType = mSelectRoutes.GetCurrentMenuItemType();
            if (leMenuType == SelectRoutes::E_MENU_ITEM_TYPE_START_POINT ||
                leMenuType == SelectRoutes::E_MENU_ITEM_TYPE_CHECKPOINT ||
                leMenuType == SelectRoutes::E_MENU_ITEM_TYPE_FINISH_POINT)
            {
                mCursor.SetActive();
                if (leMenuType == SelectRoutes::E_MENU_ITEM_TYPE_START_POINT)
                {
                    const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart = mpGuiCache->GetEventStartInfoFromLightTriggerID(   // DWARF cpp:2089
                        mSelectRoutes.GetStartLightTriggerID(mSelectRoutes.GetCurrentRound()));
                    CGS_ASSERT_AT(lpEventStart != 0, "lpEventStart", CGS_ARTIST_FILE, 2155);   // ARTIST 0x8248F6D4 li r5,0x86b (DWARF :2089 + 66)
                    const Vector2 lv2LandmarkPosInScreenSpace = MapTransform::Transform(   // DWARF cpp:2092
                        MapTransform::Flatten(lpEventStart->GetPosition()),
                        MapTransform::MakeCoordSpaceFromRect(mMainMapComponent.GetWorldRect()),
                        MapTransform::MakeCoordSpaceFromRect(mMainMapComponent.GetViewRect()) * MapTransform::GetDeviceSpace());
                    mCursor.SetPosition(lv2LandmarkPosInScreenSpace, false);
                }
                else
                {
                    const BrnGameState::LandmarkIndex lLandmarkIndex =   // DWARF cpp:2102
                        mSelectRoutes.GetCurrentlySelectedCheckpointLandmark(mSelectRoutes.GetCurrentRound());
                    GuiEventUpdateSatNav::SatNavIconInfo lLandmarkInfo;   // DWARF cpp:2103
                    mpGuiCache->GetLandmarkInfoFromIndex(lLandmarkIndex, &lLandmarkInfo);
                    const Vector2 lv2LandmarkPosInScreenSpace = MapTransform::Transform(   // DWARF cpp:2108
                        MapTransform::Flatten(Vector3(lLandmarkInfo.GetPositionLane().GetVector())),
                        MapTransform::MakeCoordSpaceFromRect(mMainMapComponent.GetWorldRect()),
                        MapTransform::MakeCoordSpaceFromRect(mMainMapComponent.GetViewRect()) * MapTransform::GetDeviceSpace());
                    mCursor.SetPosition(lv2LandmarkPosInScreenSpace, false);
                }
            }
            else
            {
                mCursor.SetInactive();   // ARTIST 0x8248F680: GuiCursor::SetInactive for the other menu item types
            }
            break;
        }

        case E_SUBSTATE_SELECTING_PRESET_EVENT:
        {
            // ARTIST asserts only lpEventStart here (0x8248F534, line 2189) and in the start-point arm (0x8248F6CC,
            // line 2155): the function holds exactly two FireAssert sites, so the preset pointer has no assert of
            // its own.
            const OnlineModeEvent* lpPreset = mpGuiCache->GetPresetEventFromEventID(muCurrentPresetEventID);
            const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =   // DWARF cpp:2123
                mpGuiCache->GetEventStartInfoFromLightTriggerID(lpPreset->GetTrafficLightTriggerId());
            CGS_ASSERT_AT(lpEventStart != 0, "lpEventStart", CGS_ARTIST_FILE, 2189);
            const Vector2 lv2LandmarkPosInScreenSpace = MapTransform::Transform(
                MapTransform::Flatten(lpEventStart->GetPosition()),
                MapTransform::MakeCoordSpaceFromRect(mMainMapComponent.GetWorldRect()),
                MapTransform::MakeCoordSpaceFromRect(mMainMapComponent.GetViewRect()) * MapTransform::GetDeviceSpace());
            mCursor.SetPosition(lv2LandmarkPosInScreenSpace, false);
            break;
        }

        default:
            break;
        }
    }

    void OnlineSelectRoute::SetActiveLandmarks()
    {
        // DWARF cpp:1259..:1265: lpEvent, lSetTrackerEvent, lActiveLandmarks, lLandmarkInfo, lpStartPointInfo, liIndex,
        // liNumCheckpoints. ARTIST stores the tracker's two header fields before the sub-state test
        // (0x8248EE04 / 0x8248EE08), asserts the count once (0x519) and holds neither the start trigger nor the tracker
        // in a local (the manager is `mpGuiCache->GetGuiTracker()` for the publish, 0x8248EFA0).
        const OnlineModeEvent* lpEvent = 0;
        GuiEventSetTracker lSetTrackerEvent;
        GuiEventSetActiveLandmarks lActiveLandmarks;
        GuiEventUpdateSatNav::SatNavIconInfo lLandmarkInfo;
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpStartPointInfo;
        s32 liIndex;
        s32 liNumCheckpoints;

        lSetTrackerEvent.miCurrentlyTrackedIndex = 0;
        lSetTrackerEvent.mbIsEntireRoute = true;
        if (meSubState == E_SUBSTATE_SELECTING_PRESET_EVENT)
        {
            lpEvent = mpGuiCache->GetPresetEventFromEventID(muCurrentPresetEventID);
            liNumCheckpoints = lpEvent->GetNumLandmarks() + 1;
        }
        else
        {
            liNumCheckpoints = mSelectRoutes.GetNumberCheckpoints(mSelectRoutes.GetCurrentRound());
        }

        lSetTrackerEvent.miNumTrackedItems = liNumCheckpoints;
        lActiveLandmarks.muNumLandmarks = static_cast<u32>(liNumCheckpoints - 1);
        CGS_ASSERT_AT(lSetTrackerEvent.miNumTrackedItems <= 64,
                   "lSetTrackerEvent.miNumTrackedItems <= GuiTracker::KI_TRACKER_STACK_SIZE", CGS_ARTIST_FILE, 1305);

        if (meSubState == E_SUBSTATE_SELECTING_PRESET_EVENT)
        {
            lpStartPointInfo = mpGuiCache->GetEventStartInfoFromLightTriggerID(lpEvent->GetTrafficLightTriggerId());
        }
        else
        {
            lpStartPointInfo = mpGuiCache->GetEventStartInfoFromLightTriggerID(
                mSelectRoutes.GetStartLightTriggerID(mSelectRoutes.GetCurrentRound()));
        }

        lSetTrackerEvent.mTrackedDataInfo[0].meIconType = GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_JUNCTION;
        lSetTrackerEvent.mTrackedDataInfo[0].muTargetSectionId = static_cast<u16>(lpStartPointInfo->GetSectionIndex());
        lSetTrackerEvent.mTrackedDataInfo[0].mTargetJunctionId = lpStartPointInfo->GetJunctionID();
        lSetTrackerEvent.mTrackedDataInfo[0].mTargetLandmarkIndex = BrnGameState::LandmarkIndex(0);
        lSetTrackerEvent.mTrackedDataInfo[0].mv3Position = lpStartPointInfo->GetPosition();

        for (liIndex = 1; liIndex < liNumCheckpoints; ++liIndex)
        {
            if (meSubState == E_SUBSTATE_SELECTING_PRESET_EVENT)
            {
                mpGuiCache->GetLandmarkInfoFromIndex(lpEvent->GetLandmark(liIndex - 1), &lLandmarkInfo);
                lActiveLandmarks.maLandmarkIndices[liIndex - 1] =
                    BrnGameState::LandmarkIndex(lLandmarkInfo.GetLandmarkIndexHalf());
            }
            else
            {
                lActiveLandmarks.maLandmarkIndices[liIndex - 1] =
                    mSelectRoutes.GetCheckpointLandmark(mSelectRoutes.GetCurrentRound(), liIndex);
                mpGuiCache->GetLandmarkInfoFromIndex(lActiveLandmarks.maLandmarkIndices[liIndex - 1], &lLandmarkInfo);
            }

            lSetTrackerEvent.mTrackedDataInfo[liIndex].meIconType = GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_LANDMARK;
            lSetTrackerEvent.mTrackedDataInfo[liIndex].mTargetJunctionId = 0;
            lSetTrackerEvent.mTrackedDataInfo[liIndex].mv3Position.SetVector(lLandmarkInfo.GetPositionLane().GetVector());
            lSetTrackerEvent.mTrackedDataInfo[liIndex].mTargetLandmarkIndex =
                lActiveLandmarks.maLandmarkIndices[liIndex - 1];
        }

        mpGuiCache->HandleSetActiveLandmarksEvent(&lActiveLandmarks);
        mpGuiCache->GetGuiTracker()->RecEvent(reinterpret_cast<const CgsModule::Event*>(&lSetTrackerEvent),
                                              lSetTrackerEvent.GetEventType(),
                                              static_cast<s32>(sizeof(lSetTrackerEvent)));
        mbWaitingForRoute = true;
    }

    void OnlineSelectRoute::UpdateCursor()
    {
        // DWARF cpp:2434..:2443. The snap list is Vector2[289] (the frame is ARTIST's 0x1330); liNumIcons has no
        // initialiser (GetSatNavIconPositions writes it).
        SelectRoutes::EMenuItemType leMenuItemType;
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart;
        Vector2 lSnapList[289];
        s32 liNumIcons;
        s32 liRoundNumber;
        mpIconManager->GetSatNavIconPositions(lSnapList, &liNumIcons);
        const GuiCursor::SnapResults lSnapResults =
            mCursor.UpdateToSnapLocations(lSnapList, static_cast<u32>(liNumIcons), false);

        if (lSnapResults.luLockedIndex == GuiCursor::SnapResults::KI_INVALID_LOCK_INDEX || liNumIcons <= 0)
            return;

        const u32 luNewEventID = mpIconManager->GetEventIDAtIndex(   // DWARF cpp:2451
            static_cast<s32>(lSnapResults.luLockedIndex));
        if (meSubState == E_SUBSTATE_SELECTING_POINT)
        {
            liRoundNumber = mSelectRoutes.GetCurrentRound();
            leMenuItemType = mSelectRoutes.GetCurrentMenuItemType();
            if (leMenuItemType == SelectRoutes::E_MENU_ITEM_TYPE_START_POINT)
            {
                lpEventStart = mpGuiCache->GetEventStartInfoFromEventID(luNewEventID);
                if (lpEventStart->GetLightTriggerID() != mSelectRoutes.GetStartLightTriggerID(liRoundNumber))
                {
                    mSelectRoutes.SetStartLightTriggerID(liRoundNumber, lpEventStart->GetLightTriggerID());
                    SetActiveLandmarks();
                    {
                        GuiAudioTriggerEvent lAudioTrigger;   // DWARF cpp:2470
                        lAudioTrigger.Construct(7, "", "CodeMapScrollEnd", "");
                        mpStateInterface->OutputGuiEvent(lAudioTrigger);
                    }
                }
            }
            else
            {
                const BrnGameState::LandmarkIndex lLandmarkIndex(luNewEventID);   // DWARF cpp:2478
                if (lLandmarkIndex != mSelectRoutes.GetCurrentlySelectedCheckpointLandmark(liRoundNumber))
                {
                    mSelectRoutes.SetCurrentlySelectedCheckpointLandmark(liRoundNumber, lLandmarkIndex);
                    SetActiveLandmarks();
                    {
                        GuiAudioTriggerEvent lAudioTrigger;   // DWARF cpp:2485
                        lAudioTrigger.Construct(7, "", "CodeMapScrollEnd", "");
                        mpStateInterface->OutputGuiEvent(lAudioTrigger);
                    }
                }
            }
        }
        else if (meSubState == E_SUBSTATE_SELECTING_PRESET_EVENT &&
                 muCurrentPresetEventID != luNewEventID)
        {
            muCurrentPresetEventID = luNewEventID;
            DisplayEventName();
            SetActiveLandmarks();
            {
                GuiAudioTriggerEvent lAudioTrigger;   // DWARF cpp:2502
                lAudioTrigger.Construct(7, "", "CodeMapScrollEnd", "");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
            }
        }
    }

    void OnlineSelectRoute::UpdateIconManager()
    {
        if (mpGuiCache == 0 || mpIconManager == 0)
            return;

        // The MapIconManager accessors DWARF lists here (SetIconFilter, SetIsDisplayingEvent,
        // SetSelectedCheckpointInMenu x2, ClearIconInfo).
        mpIconManager->SetIconFilter(MapIconManager::E_ICONFILTER_ALL);
        mpIconManager->SetIsDisplayingEvent(false);
        if (meSubState == E_SUBSTATE_SELECTING_PRESET_EVENT)
        {
            // The checkpoint is cleared before the lookup (ARTIST 0x824A95D4, then the call 0x824A95E0).
            mpIconManager->SetSelectedCheckpointInMenu(0);
            mpIconManager->mSelectedLightTriggerID =
                mpGuiCache->GetPresetEventFromEventID(muCurrentPresetEventID)->GetTrafficLightTriggerId();
        }
        else
        {
            // The inlined header accessors, no clamp (ARTIST 0x824A95FC..0x824A9648).
            mpIconManager->SetSelectedCheckpointInMenu(mSelectRoutes.GetCurrentlySelectedCheckpointIndex());
            mpIconManager->mSelectedLightTriggerID =
                mSelectRoutes.GetStartLightTriggerID(mSelectRoutes.GetCurrentRound());
        }
        mpIconManager->ClearIconInfo();
        mpIconManager->Update();

        if ((meSubState == E_SUBSTATE_SELECTING_POINT ||
             meSubState == E_SUBSTATE_SELECTING_PRESET_EVENT) &&
            !mMainMapComponent.IsZooming())
        {
            UpdateCursor();
        }
    }

    void OnlineSelectRoute::HandleControllerAxis(const CgsModule::Event* lpEvent)
    {
        if ((meSubState != E_SUBSTATE_SELECTING_POINT &&
             meSubState != E_SUBSTATE_SELECTING_PRESET_EVENT) ||
            mMainMapComponent.IsZooming())
        {
            return;
        }

        CGS_ASSERT_STREAM_AT(lpEvent != 0,
    "Invalid event in SelectRoutes::HandleControllerAxis", CGS_ARTIST_FILE, 2474);
        const CgsGui::GuiEventControllerAxis* lpAxis = static_cast<const CgsGui::GuiEventControllerAxis*>(lpEvent);
        if (lpAxis->miAxis == 0 || lpAxis->miAxis == 2)
        {
            mCursor.SetDelta(lpAxis->mfXAxis, lpAxis->mfYAxis, mpGuiCache->GetTime());
        }
    }

    void OnlineSelectRoute::UpdateAfterToggleChange(SelectRoutes::EChangedItem leChangedItem)
    {
        switch (leChangedItem)
        {
        case SelectRoutes::E_CHANGED_ITEM_LANDMARK:
            SetupPreSetRaceToggle();
            SetActiveLandmarks();
            return;

        case SelectRoutes::E_CHANGED_ITEM_CHECKPOINT:
            SetupHelpBar(true);
            SetupPreSetRaceToggle();
            SetActiveLandmarks();
            return;

        case SelectRoutes::E_CHANGED_ITEM_EDIT_NEW_CHECKPOINT:
            mbEditingNewCheckpoint = true;
            break;

        case SelectRoutes::E_CHANGED_ITEM_EDIT_CHECKPOINT:
            break;

        case SelectRoutes::E_CHANGED_ITEM_FINISHED_EDIT:
            if (mbRouteEdited)
            {
                // ARTIST OutputGuiEvent<GuiNetworkCustomRouteCreated> @82493F38:
                // {8,286,12,<checkpoint count,round>} on channel 40, twenty bytes.
                GuiNetworkCustomRouteCreated lCreatedRoute;
                const s32 laiRouteParams[2] =
                {
                    mSelectRoutes.GetNumberCheckpoints(mSelectRoutes.GetCurrentRound()),
                    mSelectRoutes.GetCurrentRound()
                };
                CGS_STATIC_ASSERT((sizeof(lCreatedRoute.maData) == sizeof(laiRouteParams)),
                              "custom-route-created payload");
                std::memcpy(lCreatedRoute.maData, laiRouteParams, sizeof(laiRouteParams));
                CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiNetworkCustomRouteCreated>) == 20), "custom-route-created wrapper");
                mpStateInterface->OutputGuiEvent(lCreatedRoute);
            }
            ShowMainMenu();
            return;

        default:
            return;
        }

        u32 lauIconsToIgnore[GuiEventDrawEventIcons::KI_MAX_ICONS_TO_IGNORE];
        s32 liNumIconsToIgnore = 0;
        if (mSelectRoutes.GetCurrentlySelectedCheckpointIndex() == 0)
        {
            // Start-point editing hides starts too close to the first checkpoint.
            GuiEventUpdateSatNav::SatNavIconInfo lFirstCheckpointInfo;
            mpGuiCache->GetLandmarkInfoFromIndex(
                mSelectRoutes.GetCheckpointLandmark(mSelectRoutes.GetCurrentRound(), 1),
                &lFirstCheckpointInfo);

            if (mpGuiCache->GetNumEventStarts() != 0)
            {
                u32 luEventStart = 0;
                do
                {
                    const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart = mpGuiCache->GetEventStartInfoFromIndex(luEventStart);
                    CGS_ASSERT_AT(lpEventStart, "lpEventStart", CGS_ARTIST_FILE, 1096);
                    if (IsWithinRouteExclusion(&lpEventStart->GetPosition(), &lFirstCheckpointInfo.GetPositionLane()))
                    {
                        lauIconsToIgnore[liNumIconsToIgnore++] = lpEventStart->GetEventID();
                        CGS_ASSERT_AT(liNumIconsToIgnore <= GuiEventDrawEventIcons::KI_MAX_ICONS_TO_IGNORE,
                            "liNumIconsToIgnore <= GuiEventDrawEventIcons::KI_MAX_ICONS_TO_IGNORE", CGS_ARTIST_FILE, 1102);
                    }
                    if (liNumIconsToIgnore == GuiEventDrawEventIcons::KI_MAX_ICONS_TO_IGNORE)
                        break;
                    ++luEventStart;
                }
                while (luEventStart < mpGuiCache->GetNumEventStarts());
            }

            mpGuiCache->GetMapIconManager()->SetUseEventIcons(
                GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_EVENT_STARTS,
                mpStateInterface, 0.5f, lauIconsToIgnore, liNumIconsToIgnore);
            muSavedCheckpointId = mSelectRoutes.GetStartLightTriggerID(mSelectRoutes.GetCurrentRound());
        }
        else
        {
            const SelectRoutes::EMenuItemType leMenuType = mSelectRoutes.GetCurrentMenuItemType();
            s32 liPreviousCheckpointOffset = 1;
            if (leMenuType == SelectRoutes::E_MENU_ITEM_TYPE_FINISH_POINT &&
                mSelectRoutes.GetNumberCheckpoints(mSelectRoutes.GetCurrentRound()) < SelectRoutes::KI_MAX_CHECKPOINTS)
            {
                liPreviousCheckpointOffset = 2;
            }

            if (mSelectRoutes.GetCurrentlySelectedCheckpointIndex() > liPreviousCheckpointOffset)
            {
                lauIconsToIgnore[liNumIconsToIgnore++] = static_cast<u32>(static_cast<s32>(
                    mSelectRoutes.GetCheckpointLandmark(
                        mSelectRoutes.GetCurrentRound(),
                        mSelectRoutes.GetCurrentlySelectedCheckpointIndex() - liPreviousCheckpointOffset)));
                CGS_ASSERT(liNumIconsToIgnore <= GuiEventDrawEventIcons::KI_MAX_ICONS_TO_IGNORE,
                    "liNumIconsToIgnore <= GuiEventDrawEventIcons::KI_MAX_ICONS_TO_IGNORE");
            }

            bool lbIgnoreNextCheckpoint = true;
            if (mpGuiCache->GetOnlineGameMode() ==
                BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN)
            {
                if (mSelectRoutes.GetCurrentlySelectedCheckpointIndex() >=
                    mSelectRoutes.GetNumberCheckpoints(mSelectRoutes.GetCurrentRound()) - 1)
                {
                    lbIgnoreNextCheckpoint = false;
                }
            }
            else if (leMenuType == SelectRoutes::E_MENU_ITEM_TYPE_FINISH_POINT)
            {
                lbIgnoreNextCheckpoint = false;
            }
            if (lbIgnoreNextCheckpoint)
            {
                lauIconsToIgnore[liNumIconsToIgnore++] = static_cast<u32>(static_cast<s32>(
                    mSelectRoutes.GetCheckpointLandmark(
                        mSelectRoutes.GetCurrentRound(),
                        mSelectRoutes.GetCurrentlySelectedCheckpointIndex() + 1)));
                CGS_ASSERT_AT(liNumIconsToIgnore <= GuiEventDrawEventIcons::KI_MAX_ICONS_TO_IGNORE,
                    "liNumIconsToIgnore <= GuiEventDrawEventIcons::KI_MAX_ICONS_TO_IGNORE", CGS_ARTIST_FILE, 1141);
            }

            if (leMenuType == SelectRoutes::E_MENU_ITEM_TYPE_FINISH_POINT)
            {
                // Finish-point editing additionally hides finish points near the start.
                const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart = mpGuiCache->GetEventStartInfoFromLightTriggerID(
                    mSelectRoutes.GetStartLightTriggerID(mSelectRoutes.GetCurrentRound()));
                CGS_ASSERT_AT(lpEventStart, "lpEventStart", CGS_ARTIST_FILE, 1154);
                if (static_cast<s32>(mpGuiCache->GetNumOnlineFinishPoints()) > 0)
                {
                    s32 liFinishPoint = 0;
                    do
                    {
                        GuiEventUpdateSatNav::SatNavIconInfo lFinishInfo;
                        mpGuiCache->GetOnlineFinishPoint(liFinishPoint, &lFinishInfo);
                        if (IsWithinRouteExclusion(&lFinishInfo.GetPositionLane(), &lpEventStart->GetPosition()))
                        {
                            lauIconsToIgnore[liNumIconsToIgnore++] = static_cast<u32>(static_cast<s32>(lFinishInfo.GetLandmarkIndexHalf()));
                            CGS_ASSERT_AT(liNumIconsToIgnore <= GuiEventDrawEventIcons::KI_MAX_ICONS_TO_IGNORE,
                                "liNumIconsToIgnore <= GuiEventDrawEventIcons::KI_MAX_ICONS_TO_IGNORE", CGS_ARTIST_FILE, 1167);
                        }
                        if (liNumIconsToIgnore == GuiEventDrawEventIcons::KI_MAX_ICONS_TO_IGNORE)
                            break;
                        ++liFinishPoint;
                    }
                    while (liFinishPoint < static_cast<s32>(mpGuiCache->GetNumOnlineFinishPoints()));
                }
            }
            else if (mSelectRoutes.GetCurrentlySelectedCheckpointIndex() == liPreviousCheckpointOffset)
            {
                // The first checkpoint additionally excludes every landmark near the start.
                const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart = mpGuiCache->GetEventStartInfoFromLightTriggerID(
                    mSelectRoutes.GetStartLightTriggerID(mSelectRoutes.GetCurrentRound()));
                CGS_ASSERT_AT(lpEventStart, "lpEventStart", CGS_ARTIST_FILE, 1186);
                if (mpGuiCache->GetWorldDataController()->GetTotalNumberOfLandmarks() > 0)
                {
                    s32 liLandmark = 0;
                    do
                    {
                        GuiEventUpdateSatNav::SatNavIconInfo lLandmarkInfo;
                        mpGuiCache->GetLandmarkInfoAtPositionInList(liLandmark, &lLandmarkInfo);
                        if (IsWithinRouteExclusion(&lLandmarkInfo.GetPositionLane(), &lpEventStart->GetPosition()))
                        {
                            lauIconsToIgnore[liNumIconsToIgnore++] = static_cast<u32>(static_cast<s32>(lLandmarkInfo.GetLandmarkIndexHalf()));
                            CGS_ASSERT_AT(liNumIconsToIgnore <= GuiEventDrawEventIcons::KI_MAX_ICONS_TO_IGNORE,
                                "liNumIconsToIgnore <= GuiEventDrawEventIcons::KI_MAX_ICONS_TO_IGNORE", CGS_ARTIST_FILE, 1199);
                        }
                        if (liNumIconsToIgnore == GuiEventDrawEventIcons::KI_MAX_ICONS_TO_IGNORE)
                            break;
                        ++liLandmark;
                    }
                    while (liLandmark < mpGuiCache->GetWorldDataController()->GetTotalNumberOfLandmarks());
                }
            }

            mpGuiCache->GetMapIconManager()->SetUseEventIcons(
                leMenuType == SelectRoutes::E_MENU_ITEM_TYPE_FINISH_POINT
                    ? GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_FINISH_POINTS
                    : GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_ONLINE_CHECKPOINTS,
                mpStateInterface, 0.5f, lauIconsToIgnore, liNumIconsToIgnore);
            muSavedCheckpointId = static_cast<u32>(static_cast<s32>(
                mSelectRoutes.GetCurrentlySelectedCheckpointLandmark(mSelectRoutes.GetCurrentRound())));
        }

        meSubState = E_SUBSTATE_SELECTING_POINT;
        const f32 lfZoomFactor = CalculateZoomFactor();
        mMainMapComponent.SetZoom(MainMapComponent::E_ZOOMFACTOR_CUSTOM, lfZoomFactor, false);
        SetupHelpBar(true);
        SetActiveLandmarks();
        mCheckpointMenuAnimator.AddOutputAptViewState("apt_Transition", "inactive", false);
        mCursorAnimator.AddOutputAptViewState("apt_Transition", "active", false);
        mEventNameAnimator.AddOutputAptViewState("apt_Transition", "inactive", false);
        mMainMapComponent.mbIsActive = true;
        if (mpIconManager)
            mpIconManager->mbIsActive = true;
    }

    // Publish the current route length and the minimum as the two small-distance strings
    // "ONLINE_ROUTE_DISTANCE" / "ONLINE_ROUTE_MINIMUM_DISTANCE", then post the "OnRouteShort"
    // overlay request that shows them.
    void OnlineSelectRoute::DisplayTooShortRouteMessage()
    {
        char lacDistance[64];

        CgsCore::SPrintf(lacDistance, sizeof(lacDistance), "%f", mpGuiCache->GetGuiTracker()->GetRouteDistance());
        mpStateInterface->GetLanguageManager()->FormatAndAddText(
            "ONLINE_ROUTE_DISTANCE", lacDistance, CgsLanguage::LanguageManager::E_FORMAT_SMALL_DISTANCE);

        CgsCore::SPrintf(lacDistance, sizeof(lacDistance), "%f", SelectRoutes::KF_MIN_ROUTE_DISTANCE);
        mpStateInterface->GetLanguageManager()->FormatAndAddText(
            "ONLINE_ROUTE_MINIMUM_DISTANCE", lacDistance, CgsLanguage::LanguageManager::E_FORMAT_SMALL_DISTANCE);

        GuiOverlayRequest lWire;
        lWire.Construct("OnRouteShort");
        lWire.AddMessageParam(CgsGui::E_POPUPPARAMTYPES_STRING_ID, "ONLINE_ROUTE_DISTANCE");
        lWire.AddMessageParam(CgsGui::E_POPUPPARAMTYPES_STRING_ID, "ONLINE_ROUTE_MINIMUM_DISTANCE");
        mpStateInterface->OutputGuiEvent(lWire);
    }
}

#undef CGS_ARTIST_FILE
