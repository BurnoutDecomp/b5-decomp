#include <float.h>
#include "GameSource/Replays/BrnReplayGuiModuleStaticLayout.h"
#include "GameSource/Replays/Serialisers/BrnReplayGuiModuleSerialiser.h"
#include "GameSource/Gui/Flow/HUD/States/BrnFBurnMainHudState.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/States/BrnFBurnMainHudState.cpp"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // CgsGui::StateInterface
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                      // CgsGui::GuiAccessPointers
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // the state in-queue
#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"              // streamed native assert
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"  // Start/StopMonitor
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                // CgsDev::Log (deferral gap log)
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiPerfmons.h"                                // GuiPerfmons::miHudStateUpdate
#include "rw/math/fpu/scalar_operation.h"                                 // rw::math::fpu::Min<float> (the ident tick)
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                     // GuiEventDriveThruDiscovered / GuiEventChangeDistrict
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h" // CgsGui::GuiEventAptTriggerPayload (event 21, typed)
#include "GameSource/Gui/Flapt/BrnFlaptManager.h"                         // BrnFlapt::FlaptManager
#include "GameSource/Gui/Flapt/BrnFlaptFileRef.h"                         // BrnFlapt::FileRef
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipInstance.h"               // BrnFlapt::MovieClipInstance::ResetTimeline
#include "GameSource/GameState/Progression/BrnProfile.h"                  // Profile::FindCar / GetSeenTrophyUnlockSequence (event 350)
#include "GameSource/GameState/Progression/BrnProgressionCarData.h"       // CarData::WasUnlockSequenceAlreadyShown (event 350)
#include "SharedClasses/Progression/BrnProgressionData.h"                 // ProgressionData::GetTrophyUnlock (event 350)
#include "SharedClasses/Progression/BrnTrophyUnlockData.h"                // TrophyUnlockData (event 350)

#include <cstdio>    // std::snprintf (the one-shot deferral log)
#include <cstdlib>   // getenv (the opt-in trophy witness)
#include <cstring>   // std::strcmp (the apt transition-name dispatch)

// BrnGui::FBurnMainHudState -- reconstructed from BURNOUT_X360_ARTIST.XEX (per-function
// addresses in the header). FBURN_MAIN: the free-drive main HUD. The state captures the
// GuiCache, loads the 42-entry HUD resource list (the B5RaceHud apt + its aux component
// imports), shows the FLAPT persistent HUD's "RaceMainHUD_mc" clip, mounts the
// "B5RaceHud" apt movie on the view channel, then runs the per-frame HUD event dispatch.
//
// COMPONENT DEFERRALS. The X360 state is a ~0x5350-byte aggregate of HUD components.
// The components whose TUs are reconstructed are driven for real: InGameMessages, the
// FULL DistrictMarker, JunctionInfo and Odometer (all three landed by the H1 wave,
// 2026-08-25), FriendsList + change icon, and the Flapt animators. The components whose
// TUs are NOT yet reconstructed -- the SatNav body, BoostMessageManager, and the
// RoadRule lifecycle -- are deferred: each call site keeps the X360 control flow (the
// gate bytes, the event routing) and logs the gap once instead of inventing a body.
namespace BrnGui
{
    namespace
    {

        // (The apt movie mount/unmount goes through StateInterface::PlayAptMovie, not a
        // hand-rolled record: its GuiEventPlayAptMovie carries an 8-byte name pointer on
        // x64, so it must be posted at its true sizeof -- a hardcoded 20-byte post
        // truncates the trailing level field and the ViewModule reads a garbage level.)

        s32 GuiCache_GetGameModeType(const GuiCache* lpGuiCache)
        {
            return lpGuiCache->GetGameMode();
        }


    }

    // =======================================================================
    //  The static .rdata tables (values read from the XEX image; see
    //  scratch/fburn_rdata*.txt for the raw dump + name resolution)
    // =======================================================================

    // @ 0x82F26230 (count @ 0x82F2622C == 42): the B5RaceHud apt movie plus its aux
    // component imports (type 7 == GUIAPT aux import; type 11 == texture). The name
    // comments are off_82F278E0[id] from the image.
    CgsGui::sResourceTuple       FBurnMainHudState::maResourcesToLoad[] =
    {
        { 192u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5RaceHud
        {  29u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // TextField
        {  32u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // Timer
        {  23u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5NorthIndicatorComponent
        {  37u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5HudMessage
        {  27u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // CountdownIcon
        { 200u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5SatNavComponent
        {  25u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // SatNavDistance
        {  26u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // SatNavStatic
        { 199u, CgsGui::E_GUI_RESOURCETYPE_LOCALISED_TEXT },  // SatNavMap
        { 201u, CgsGui::E_GUI_RESOURCETYPE_LOCALISED_TEXT },  // SatNavMask
        {  60u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // BoostMessage
        {  56u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5Triggers
        {  62u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5PositionIndicatorComponent
        {  64u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // DistrictIcon
        {  65u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // DistrictMarker
        {  33u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5RoadRuleComponent
        {  40u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5CustomComponentTexture
        {  22u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5ComponentUnity
        {  38u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5CrashedHudMessages
        {  39u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5PreRaceMessageComponent
        {  36u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5MenuItem
        {  58u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5ScrollableSelection
        {  59u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5HelpItem
        {  41u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5MapCursor
        {  44u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5ProgressBar
        {  45u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5MugShot
        {  47u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // Ticker
        {  34u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5MenuToggle
        {  57u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // Toggle
        {  61u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5ControllerButtons
        {  63u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5HelperComponents
        {  69u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5ColourSelector
        {  73u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5RaceEventInfo
        {  74u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5SatNavOverlay
        {  75u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5PositionTableComponent
        {  76u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5FriendList
        {  81u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5PaybackComponent
        {  84u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5RoadSigns
        {  87u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5ShowTimeBar
        {  89u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5JunctionInfoComponent
        {  90u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5VersionTextComponent
    };
    u32       FBurnMainHudState::muNumResourcesToLoad = 42;

    // @ 0x8205AED8: the 56 event ids OnEnter registers (values from the image).
    const s32 FBurnMainHudState::maiEventToObserve[] =
    {
          6,  21, 199, 200,  79, 154, 156, 224, 205, 148, 158, 226, 227,  64,
        206, 377, 379, 218, 367, 382, 368, 383, 384, 385, 386, 387, 388, 389,
        390, 391, 365, 364, 394, 401, 400, 333, 335, 336, 338, 339, 340, 341,
        343, 101, 102, 103, 104,  94,  95, 106, 221, 222, 311, 314, 309, 350,
    };
    const s32 FBurnMainHudState::miNumEventsObserved = 56;

    // =======================================================================
    //  OnEnter  @ 0x8247B0E8
    // =======================================================================
    // Reset the phase machine, register the 56 observed events, post the view-option
    // record, resolve + show the FLAPT persistent HUD's "RaceMainHUD_mc" clip, then
    // construct/prepare the HUD components against the FLAPT file and post the entry
    // records ({1,94 ch40}, {1,215 flag1 ch41}, {1,96 flag1 ch40}, {1,308 ch40}).
    void FBurnMainHudState::OnEnter()
    {
        meInternalState        = E_RACEINTERNALSTATE_SETUPSTATE;
        mpCache             = 0;
        mbFriendsList   = false;

        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        CgsGui::GuiEventClearScreenSet lClearScreen;   // DWARF cpp:303
        lClearScreen.meClearScreen = CgsGui::GuiEventClearScreenSet::E_CLEAR_SCREEN_INACTIVE;
        lClearScreen.mfAlpha       = 1.0f;
        mpStateInterface->OutputViewState(lClearScreen);

        // The FLAPT persistent HUD file: access pointers -> FlaptManager -> file 0 ->
        // root movie clip -> the RaceMainHUD_mc child, shown + timeline-reset.
        CgsGui::GuiAccessPointers* lpAccessPointers = mpStateInterface->GetAccessPointers();
        BrnFlapt::FlaptManager* lpFlaptManager = lpAccessPointers->GetFlaptManager();

        BrnFlapt::FileRef lFile = lpFlaptManager->GetFile(BrnFlapt::E_FLAPTFILE_HUD);
        mMainHUDMovieclip = lFile.GetRootMovieClip().FindChildMovieClip("RaceMainHUD_mc");
        mMainHUDMovieclip.SetVisible(true);
        mMainHUDMovieclip.ResetTimeline();

        mpStateInterface->GetAccessPointers()->GetSerialiser()->GetStaticLayout()->EndMessage();

        // ---- component construction against the FLAPT file ----------------------
        // [H3b] X360 OnEnter @0x8247B0E8: SatNavComponent::Construct(&this->+0x160,
        // this->+0x1C iface, 0, mode 0) -- track-player mode, no parent name.
        mSatNavComponent.Construct(mpStateInterface, 0,
                                   SatNavComponent::E_SAT_NAV_MODE_TRACK_PLAYER);

        // [gateui r3] THE LAST RUNG OF THE gateui LADDER, landed. X360 OnEnter @0x8247B0E8:
        //     InGameMessagesComponent::Construct(&this->field_3E8, "hudMessages_mc",
        //                                        this->field_1C, 0);
        //     ... assert mpCache (CgsGuiShared.h:201) ...
        //     InGameMessagesComponent::SetInGameMessagesQueue(&this->field_3E8,
        //                                                     guiCache + 16512);
        //     InGameMessagesComponent::Prepare(&this->field_3E8, "hudMessages_mc", lFile);
        // Round 2's park ("that component's Construct/Prepare TU is unreconstructed") was
        // wrong twice over: Prepare/AddMessage/Update/TerminateMessages were already bodied,
        // and the ONLY missing piece was this Construct call plus the component's five
        // private bodies -- all of which now exist (BrnInGameMessagesComponent.cpp).
        mHudMessageComponent.Construct("hudMessages_mc", mpStateInterface, 0);

        // ⭐ [gateui r4] CE-4: THE QUEUE HAND-OFF, LANDED. X360 OnEnter @0x8247B0E8 lines
        // 91-108, verbatim:
        //     v11 = this->field_1C;                                    // mpStateInterface
        //     if ( !*(v11 + 4) ) assert "mpAccessPointers != NULL"
        //                        (CgsGuiStateInterface.h:344)
        //     v12 = *(v11 + 4);                                        // the access pointers
        //     if ( !*(v12 + 16) ) assert "mpCache" (CgsGuiShared.h:201)
        //     SetInGameMessagesQueue(&field_3E8, *(v12 + 16) + 16512);
        // 16512 == 0x4080 == the GuiCache's by-value InGameMessagesQueue, which round 4
        // homed as a named member (BrnGuiCache.h :: mInGameMessagesQueue) -- so the raw
        // console offset is replaced by the accessor, which is the only correct move on a
        // host where every pointer ahead of it in the cache has widened.
        {
            CgsGui::GuiAccessPointers* lpAccessPointers = mpStateInterface->GetAccessPointers();
            GuiCache* lpGuiCache = static_cast<GuiCache*>(lpAccessPointers->GetGuiCache());
            mHudMessageComponent.SetInGameMessagesQueue(lpGuiCache->GetInGameMessagesQueue());
        }

        mHudMessageComponent.Prepare("hudMessages_mc", lFile);

        // [H1] X360 OnEnter @0x8247B0E8: the full marker lifecycle (the old "only the
        // SetHideCountyIcon slice" deferral retired with the View ODR-fork).
        mDistrictMarker.Construct("marker_mc", mpStateInterface, 0);
        mDistrictMarker.Prepare("marker_mc", lFile);

        mbFirstFrame = true;   // X360 +0x8AC := 1

        // X360 OnEnter @0x8247B3A8..C8: Construct("BoostManager", mpStateInterface, 0)
        // then Prepare("BoostManager", lFile) on the +0x8B0 member.
        mBoostMessageManager.Construct("BoostManager", mpStateInterface, 0);
        mBoostMessageManager.Prepare("BoostManager", lFile);

        // The "EventHud_Animator" pair + the road-rule/friends components are real.
        mGeneralTransitionComponentApt.Construct("EventHud_Animator", mpStateInterface, 0);
        mGeneralTransitionComponentFlapt.Construct(0, mpStateInterface, 0);
        mGeneralTransitionComponentFlapt.Prepare("EventHud_Animator", lFile, 0);

        // [H2] X360 OnEnter @0x8247B0E8: Construct("RoadRule_mc", iface, 0, 1) --
        // apt layer index 1 (the B5RaceHud mount level; the component's sound events
        // carry it) -- then Prepare against the loaded file.
        mRoadRuleComponent.Construct("RoadRule_mc", mpStateInterface, 0, 1);
        mRoadRuleComponent.Prepare("RoadRule_mc", lFile);

        // ARTIST 0x8247B488..0x8247B4C8: the change icon is built between the list's
        // Construct and Prepare (as RaceMainHudState::OnEnter does).
        mFriendsList.Construct("friendList", mpStateInterface, 0);
        mFriendsListChangeIcon.FriendsListChangeIconComponent::Construct("FriendListChange_mc", mpStateInterface, 0);
        mFriendsListChangeIcon.Prepare("FriendListChange_mc", lFile);
        mFriendsList.Prepare("friendList", lFile);

        GuiEventFriendListShowing lFriendListShowingEvent;   // DWARF cpp:407
        lFriendListShowingEvent.mbNowShowing = false;
        mpStateInterface->OutputGuiEvent(lFriendListShowingEvent);

        // [H1] X360 OnEnter @0x8247B0E8 (asm h1_dump.txt): JunctionInfo then Odometer,
        // between the {1,94} post and the Ident animator. The X360 Odometer call carries
        // (name, iface, 0, -1); JunctionInfo's Hex-Rays view shows three args (its body
        // ignores the parent-name/layer pair) -- the same (0, -1) tail is passed.
        mJunctionInfoComponent.Construct("JunctionInfo_mc", mpStateInterface, 0, -1);
        mJunctionInfoComponent.Prepare("JunctionInfo_mc", lFile);
        mOdometerComponent.Construct("Odometer_mc", mpStateInterface, 0, -1);
        mOdometerComponent.Prepare("Odometer_mc", lFile);

        mIdentAnimator.Construct("Ident_Animator", mpStateInterface, 0);
        mIdentAnimator.Prepare("Ident_Animator", lFile, 0);

        mbIdentRunning    = false;   // +0x53C8 := 0
        miNumIdentAnimations  = 0;       // +0x53D0 := 0
        mfNextIdentTransInTime  = 0.0f;    // +0x53CC := 0.0
        mfBlackBarsCurrentValue   = 0.0f;    // +0x53D4 := 0.0

        GuiEventShowHideAboveCar lShowHideAboveCar;           // DWARF cpp:458
        lShowHideAboveCar.mbShow = true;
        mpStateInterface->OutputViewState(lShowHideAboveCar);
        GuiSetEasyDriveNotAllowedEvent lAllow;                // DWARF cpp:473
        lAllow.mbAllowed = true;
        mpStateInterface->OutputGuiEvent(lAllow);
        GuiEventGameCompleteRequest lIsGameComplete;          // DWARF cpp:479
        mpStateInterface->OutputGuiEvent(lIsGameComplete);

        mbCheckedForNewTrophyUnlocks = false;   // +0x53D8 := 0
    }

    // =======================================================================
    //  OnLeave  @ 0x82480B88
    // =======================================================================
    void FBurnMainHudState::OnLeave()
    {
        meInternalState = E_RACEINTERNALSTATE_IDLE;   // X360 +0x38 := 4

        if (mbFriendsList)
        {
            // The two inline accessors carry their asserts (CgsGuiStateInterface.h:344,
            // CgsGuiShared.h:201), as in RaceMainHudState::OnLeave.
            if (mpStateInterface->GetAccessPointers()->GetGuiCache()->IsFriendsListOpen())
            {
                mFriendsList.Close();
            }
        }

        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // Unmount the HUD apt: the empty-name record on the level the mount used (the
        // ViewModule's case-18 handler treats a <=1-char name as "clear this level").
        mpStateInterface->PlayAptMovie("", 1);

        mMainHUDMovieclip.SetVisible(false);

        // [H1] "transout" across the animator set, in the console's own order (OnLeave
        // @0x82480B88): the marker's two container movies (the X360 vcalls slot 3 ==
        // FlaptIconComponent::SetState on this+0x840/+0x854 -- the direct member pokes the
        // marker header friend-grants), the junction panel, the EventHud animator, then the
        // odometer's active text.
        mDistrictMarker.mCountyContainerMovie.SetState("transout");
        mDistrictMarker.mDistrictContainerMovie.SetState("transout");
        mJunctionInfoComponent.Run("transout");
        mGeneralTransitionComponentFlapt.Run("transout");
        mOdometerComponent.TransOutActiveText();

        // DWARF lShowHideSatNav (cpp:1167): hide the GPS map with no fade; the same record is posted on the
        // view channel and handed to the component, which is then destructed.
        GuiEventShowHideSatNav lShowHideSatNav;
        lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, false, 0.0f);
        mpStateInterface->OutputViewState(lShowHideSatNav);

        if (mbSatNav)
        {
            // [H3b] X360 OnLeave: the hide mirror then Destruct.
            mSatNavComponent.RecvEvent(
                reinterpret_cast<const CgsModule::Event*>(&lShowHideSatNav), 213);
            mSatNavComponent.Destruct();
        }
        if (mbRoadRuleComponent)
        {
            mRoadRuleComponent.EndTimers();   // [H2] X360 OnLeave @0x82480B88
        }

        {
            GuiEventShowHideBoostBar lShowHideBoostBar;
            lShowHideBoostBar.mbShow = false;
            mpStateInterface->OutputViewState(lShowHideBoostBar);
        }
        {
            GuiEventShowHideAboveCar lShowHideAboveCar;
            lShowHideAboveCar.mbShow = false;
            mpStateInterface->OutputViewState(lShowHideAboveCar);
        }
        GuiEventFriendListShowing lFriendListShowing;   // DWARF cpp:1195
        lFriendListShowing.mbNowShowing = false;
        mpStateInterface->OutputGuiEvent(lFriendListShowing);

        // { 2, 536, 12 } + the GuiEventTickerClearMessages byte pair (DWARF
        // BrnGuiEventTypeDefs.h:301/302) { 0, 1 }: ARTIST OnLeave @0x82480E20..0x82480E3C
        // `stb 0` / `stb 1` into a scratch half-word, then one `sth` at wrapper +0xC.
        {
            GuiEventTickerClearMessages lClearTicker;   // DWARF cpp:1200
            lClearTicker.mbForceFadeOut = false;
            lClearTicker.mbDeleteChallengeMessages = true;
            mpStateInterface->OutputGuiEvent(lClearTicker);
        }

        // { 12, 204, 12, 5, 6, ... } -- the 24-byte id-204 record with the 5/6 pair.
        {
            struct GuiEvent204 : public CgsGui::GuiEvent<204>
            {
                s32 miValueA;   // 5
                s32 miValueB;   // 6
                s32 miPad;
                GuiEvent204() : miValueA(5), miValueB(6), miPad(0) {}
            } lEvent;
            mpStateInterface->OutputViewState(lEvent);
        }
    }

    // =======================================================================
    //  Update  @ 0x82481A10 -- the phase dispatch
    // =======================================================================
    void FBurnMainHudState::Update()
    {
        CgsDev::PerfMonCpu::StartMonitor(GuiPerfmons::miHudStateUpdate);

        switch (meInternalState)
        {
        case E_RACEINTERNALSTATE_SETUPSTATE:
            meInternalState = E_RACEINTERNALSTATE_SETUPSTATE;   // @0x82481A64/6C
            if (!UpdateSetupState())
                break;
            // fall through -- @0x82481A80
        case E_RACEINTERNALSTATE_LOADING:
            meInternalState = E_RACEINTERNALSTATE_LOADING; // @0x82481A80/88
            if (!UpdateLoading())
                break;
            // fall through -- @0x82481A9C
        case E_RACEINTERNALSTATE_WF_INIT:
            meInternalState = E_RACEINTERNALSTATE_WF_INIT;  // @0x82481A9C/A4
            if (!UpdateWFInit())
                break;
            // fall through -- @0x82481AB8
        case E_RACEINTERNALSTATE_RUNNING:
            meInternalState = E_RACEINTERNALSTATE_RUNNING; // @0x82481AB8/C0
            UpdateRunning();
            break;
        case E_RACEINTERNALSTATE_IDLE:
            meInternalState = E_RACEINTERNALSTATE_IDLE; // @0x82481ACC/D0
            break;
        default:
            {
                // ARTIST streams the invalid phase into the shared assert buffer, then
                // fires the original FBurnMainHudState.cpp:1282 assertion.
                CgsDev::Assert::BeginAssert();
                CgsDev::StrStream lAssertStream(
                    CgsDev::Assert::gpcMessageBuffer,
                    CgsDev::Assert::giMessageBufferSize);
                lAssertStream << "Should never call update in the following state";
                lAssertStream << static_cast<s32>(meInternalState);
                CgsDev::Assert::FireAssert(
                    CgsDev::Assert::gpcMessageBuffer,
                    CGS_ASSERT_LOCATION("..\\..\\..\\GameSource\\Gui/Flow/HUD/States/BrnFBurnMainHudState.cpp",
                    1282));
                CgsDev::Assert::EndAssert();
            }
            break;
        }

        if (meInternalState != E_RACEINTERNALSTATE_IDLE)
            UpdatePermenant();

        // ARTIST clears the state in-queue after UpdatePermenant and before StopMonitor;
        // phase fallthrough lets queued GUI events (including 549) survive until RUNNING.
        mpInGuiEventQueue->Clear();

        CgsDev::PerfMonCpu::StopMonitor(GuiPerfmons::miHudStateUpdate);
    }

    // =======================================================================
    //  UpdateSetupState  @ 0x82480EA0
    // =======================================================================
    bool FBurnMainHudState::UpdateSetupState()
    {
        const CgsModule::Event* lpEvent;   // DWARF cpp:1302
        s32 liEventSize;                   // DWARF cpp:1303
        s32 liEventId;                     // DWARF cpp:1304

        mpCache = 0;

        // ARTIST 0x82480EBC / 0x82480F70 reload the queue pointer (this + 0x18) at each call and test nothing
        // before the first GetFirstEvent (no null guard), nor store into lpEvent / liEventSize first.
        liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            if (liEventId == 64)
            {
                const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);   // DWARF cpp:1314
                CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0, "Invalid cache in FBurnMainHudState::OnEnter", CGS_ARTIST_FILE, 1322);   // cpp:1322
                mpCache = lpCacheEvent->mpCachePointer;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        if (mpCache == 0)
            return false;

        // The pause gate: no active controller and no loading screen -> hand the FSM "PAUSE"
        // (ARTIST 0x82480F98..0x82480FB4 reads cache +0x4B38, the active-controller index, then +0x13B90;
        // the PC-era text compared the game mode at +0x9E58 here).
        if (mpCache->GetActiveControllerIndex() == -1 && !mpCache->IsLoadingScreenVisible())
        {
            SendStateEvent("PAUSE");
            return false;
        }

        mbHudMessages = true;   // +333
        mbBoostBar             = true;   // +334
        mbBoostMessages  = true;   // +335
        mbRoadRuleComponent      = true;   // +336
        mbFriendsList    = true;   // +337
        mbJunctionInfo   = true;   // +338
        mbOdometer       = true;   // +339
        mbB5Ident       = true;   // +340
        mbDistrictMarker = true;   // +341
        mbSatNav         = true;   // +332

        // [H3b] X360 UpdateSetupState @0x82480EA0: bind the cache into the component,
        // mirror the cache's sat-nav filter pair, and arm/disarm the events filter.
        mSatNavComponent.SetCachePointer(mpCache);
        meSatNavEventFilter  = mpCache->GetSatNavEventFilter();          // cache+0x8034
        mbEventFilterEnabled = mpCache->GetSatNavEventFilterEnabled();   // cache+0x8038
        if (!mbEventFilterEnabled)
            DisableSatNavEventsFilter();
        else
            EnableSatNavEventsFilter();

        GuiEventEventStateRequest lRequestEventStates;   // DWARF cpp:1389
        mpStateInterface->OutputGuiEvent(lRequestEventStates);

        if (mbHudMessages)
        {
            // [gateui r3] X360 UpdateSetupState @0x82480EA0 (0x82481084..0x824810BC), verbatim:
            //     SetController (GuiCache::GetHudMessageController(cache));
            //     SetDirector   (GuiCache::GetHudMessageDirector  (cache));
            //     SetGameMode   (*(cache + 40536));
            // ARTIST calls GetHudMessageController unconditionally: it tests no pointer first.
            mHudMessageComponent.SetController(mpCache->GetHudMessageController());

            mHudMessageComponent.SetDirector(mpCache->GetHudMessageDirector());
            mHudMessageComponent.SetGameMode(mpCache->GetGameMode());   // cache + 0x9E58 (ARTIST 0x824810B8)
        }

        if (mbRoadRuleComponent == true)   // cmplwi 1 (ARTIST 0x824810C0)
        {
            // [H2] X360 UpdateSetupState @0x82480EA0 tail: adopt the cache, then
            // adopt its active road rule.
            mRoadRuleComponent.SetCachePointer(mpCache);
            mRoadRuleComponent.InitialiseMode();
        }

        return true;
    }

    // =======================================================================
    //  UpdateLoading  @ 0x8247C640
    // =======================================================================
    bool FBurnMainHudState::UpdateLoading()
    {
        // ARTIST @0x8247C640 carries no null assert on mpCache here.
        bool lbReturnValue = false;

        if (mpCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
        {
            if (mbSatNav)
            {
                mSatNavComponent.LoadResources();   // [H3b] X360 UpdateLoading @0x8247C640
            }

            // Mount the HUD apt movie at level 1; the name comes from the resource-name table
            // (ARTIST @0x8247C6B0: `lwz r11, 0x300(r11)` off gGuiResourceIdentifier == "B5RaceHud").
            mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_HUD_RACE], 1);

            SetExpectedAptComponentList();
            lbReturnValue = true;
        }

        return lbReturnValue;
    }

    // =======================================================================
    //  SetExpectedAptComponentList  @ 0x82475328
    // =======================================================================
    // ARTIST clears this state's 64 component IDs before installing the empty list.
    void FBurnMainHudState::SetExpectedAptComponentList()
    {
        mpCache->ClearExpectedAptComponentList(E_GUIFLOW_HUD);
        for (u32 luIndex = 0; luIndex < KU_MAX_INIT_COMPONENTS_NUM; ++luIndex)
            mauExpectedComponentIds[luIndex] = 0;
        muNumExpectedComponents = 0;
        mpCache->SetExpectedAptComponentList(E_GUIFLOW_HUD, mauExpectedComponentIds,
                                             muNumExpectedComponents);
    }

    // =======================================================================
    //  UpdateWFInit  @ 0x8247C710
    // =======================================================================
    // Locals, scopes and calls are DWARF's (_compile/BrnGuiHUDUnity.cpp:5659). Remaining difference (91.5, not exact): ARTIST loads the 0.0f
    // fade time (0x82001CC0) separately in each engine arm and keeps the OFF arm first (0x8247C830), where this XDK hoists the common record
    // stores and the literal ahead of the branch into f31 (frame 0xC0 against ARTIST's 0xB0); no DWARF fact separates the two Construct calls.
    bool FBurnMainHudState::UpdateWFInit()
    {
        bool lbReturnValue = false;   // DWARF cpp:1501

        if (mpCache->AreAllAptComponentsInitialised(E_GUIFLOW_HUD))
        {
            if (mbRoadRuleComponent)
            {
                // { 8, 327, 16 } on the gui-out channel, then the road-rule begin sweep. The payload
                // is GuiEventRoadRuleDataRequest's one CgsID (DWARF BrnGuiEventTypeDefs.h:1291
                // mRoadId), 8-aligned: ARTIST 0x8247C758 `std r27(=0), 0x70` at wrapper +0x10.
                struct GuiEvent327 : public CgsGui::GuiEvent<327>   // DWARF cpp:1516 lRRRequest (GuiEventRoadRuleDataRequest)
                {
                    CgsID mRoadId;
                    GuiEvent327() : mRoadId(0) {}
                } lRRRequest;

                mpStateInterface->OutputGuiEvent(lRRRequest);

                // [H2] X360 UpdateWFInit @0x8247C710: replay any rule already live in the
                // cache (the by-type flags @cache+0xAC44) into the fresh panel. The sweep steps through
                // the header-inline BrnStreetData::operator++ (BrnChallengeData.h:56, the assert at 0x8247C7C0).
                for (BrnStreetData::ScoreType leScoreType = BrnStreetData::E_SCORE_TYPE_START;   // :1520
                     leScoreType < BrnStreetData::E_SCORE_TYPE_COUNT;
                     leScoreType++)
                {
                    if (mpCache->IsRoadRuleActive(leScoreType) == true)
                    {
                        mRoadRuleComponent.HandleRoadRuleBegin(leScoreType);
                    }
                }
            }

            // The player engine state (X360 cache word +0x4B20 == 19232; assert OFF or ON). THE REVEAL
            // GATE: ENGINE_ON composes the HUD visible, ENGINE_OFF parks the master
            // "EventHud_Animator" on its invisible transition frame and leaves it there.
            CGS_ASSERT_AT((GuiPlayerEngineEvent::E_ENGINE_OFF == mpCache->GetPlayerEngineState()) || (GuiPlayerEngineEvent::E_ENGINE_ON == mpCache->GetPlayerEngineState()),
                       "( GuiPlayerEngineEvent::E_ENGINE_OFF == mpCache->GetPlayerEngineState( )) || ( GuiPlayerEngineEvent::E_ENGINE_ON == mpCache->GetPlayerEngineState( ))", CGS_ARTIST_FILE, 1536);   // cpp:1536

            GuiEventShowHideSatNav lShowHideSatNav;   // DWARF cpp:1531
            if (mpCache->GetPlayerEngineState() != GuiPlayerEngineEvent::E_ENGINE_ON)
            {
                mGeneralTransitionComponentApt.AddOutputAptViewState("apt_Transition", "invisible", false);
                mGeneralTransitionComponentFlapt.Run("invisible");
                {
                    GuiEventShowHideBoostBar lShowHideBoostBar;   // :1571
                    lShowHideBoostBar.mbShow = false;
                    mpStateInterface->OutputViewState(lShowHideBoostBar);
                }
                lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, false, 0.0f);
                mpStateInterface->OutputViewState(lShowHideSatNav);
                mpStateInterface->OutputInternalState(lShowHideSatNav);
            }
            else
            {
                lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, true, 0.0f);
                mpStateInterface->OutputViewState(lShowHideSatNav);
                mpStateInterface->OutputInternalState(lShowHideSatNav);   // ch42 mirror
                // X360 @0x8247C710: BOTH halves of the "EventHud_Animator" pair -- the
                // apt-view-state write the movie's AS polls (field_A40) AND the FLAPT
                // goto-and-play (field_ACC). The apt write is what makes the HUD's master
                // transition play (the movie starts on its invisible frame).
                mGeneralTransitionComponentApt.AddOutputAptViewState("apt_Transition", "visible", false);
                mGeneralTransitionComponentFlapt.Run("visible");
                {
                    GuiEventShowHideBoostBar lShowHideBoostBar;   // :1544
                    lShowHideBoostBar.mbShow = true;
                    mpStateInterface->OutputViewState(lShowHideBoostBar);
                }
            }

            // [H3b] X360 UpdateWFInit: mirror the show record into the component.
            // ⭐ [hud reveal gate 2026-08-25] FIXED: mu8Show was HARDCODED to 1 here, so the
            // sat-nav icon set was told "visible" even on the ENGINE_OFF arm -- which is why the
            // yellow player chevron kept drawing over the junkyard with no minimap under it.
            // The console does NOT pass a constant. Its single RecvEvent(213) call site
            // @0x8247CA28 takes `addi r4, r1, var_60` -- the SAME 24-byte stack record each arm
            // has just filled -- and the two arms write DIFFERENT show bytes into it:
            //     ENGINE_OFF arm @0x8247C898  stb r27, var_5C+4      with `li r27, 0` @0x8247C720
            //     ENGINE_ON  arm @0x8247C934  stb r28, var_5C+4      with `li r28, 1` @0x8247C920
            // (two distinct registers for the one field is itself the tell -- a shared constant
            // would have reused one). So the mirror carries THE ARM'S OWN FLAG, exactly like the
            // {12,213,flag} pair each arm posts on channels 0x29/0x2A just above.
            if (mbSatNav)
            {
                mSatNavComponent.RecvEvent(
                    reinterpret_cast<const CgsModule::Event*>(&lShowHideSatNav), 213);
            }

            CGS_ASSERT_AT(mpCache != 0, "mpCache", CGS_ARTIST_FILE, 1584);   // ARTIST 0x8247CA38, li r5,0x630
            mpCache->SetHudMessagingActive(true);   // X360 stb 1 @cache+0x407C (@0x8247CA58)

            if (mbFriendsList)
            {
                mFriendsList.SetGuiCachePointer(mpCache);
                if (mpCache->IsFriendsListChangePending() == true)
                    mFriendsListChangeIcon.ShowNow();
                mFriendsList.AttemptStateRestore();
            }

            // @0x8247CAA0..0x8247CAB4: the +0x155-gated mirror of cache byte +0x4B4C into +0x89A is the
            // header-inline DistrictMarkerComponent::SetOnline (DWARF's call list), as in RaceMainHudState.
            if (mbDistrictMarker)
            {
                mDistrictMarker.SetOnline(mpCache->IsOnlineStartInProgress());
            }

            if (mbOdometer)
            {
                mOdometerComponent.TransIn();   // [H1] X360 UpdateWFInit tail
            }

            lbReturnValue = true;
        }

        return lbReturnValue;
    }

    // =======================================================================
    //  UpdateRunning  @ 0x8247B660 -- the RUNNING per-frame event dispatch
    // =======================================================================
    // The locals are DWARF's (_compile/BrnGuiHUDUnity.cpp, FBurnMainHudState::UpdateRunning, cpp:499..:1119): lpEvent / liEventSize /
    // liEventId at :499..:501, then one typed pointer per arm. The queue is read through mpInGuiEventQueue at every use, with no null
    // guard (ARTIST 0x8247B688 calls GetFirstEvent straight away). The arms follow the source order the DWARF line numbers give; ARTIST's
    // layout agrees within each partition of the compare tree: the table over ids 6..226 (0x8247BB04..0x8247BDD4), the id-227 pivot
    // (0x8247BE4C) and the table over ids 311..401 (0x8247C008..0x8247C2BC, the 218 / 364.. group first).
    void FBurnMainHudState::UpdateRunning()
    {
        const CgsModule::Event* lpEvent;   // :499
        s32 liEventSize;                   // :500
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);   // :501

        // X360 head @0x8247B68C..0x8247B6B0 -- the per-frame sat-nav pre-pass: SatNavComponent::ClearIconInfo, header-inline
        // (BrnSatNav.h:303; DWARF call list SatNavComponent::ClearIconInfo, MapIconManager::ClearIconInfo).
        if (mbSatNav)
            mSatNavComponent.ClearIconInfo();

        while (lpEvent != 0)
        {
            switch (liEventId)
            {
            case 154:
                if (mbHudMessages)
                    mHudMessageComponent.AddMessage(lpEvent);                  // @0x8247BB18
                break;
            case 156:
                if (mbHudMessages)
                    mHudMessageComponent.TerminateMessages();                  // @0x8247BB30
                break;
            case 199:
            case 200:
                UpdateSatNav(lpEvent, liEventId);                              // @0x8247BB44
                break;
            case 79:
                // DWARF call list: StateInterface::GetAccessPointers, GuiAccessPointers::GetGuiCache (ARTIST 0x8247BB5C / 0x8247BB60 keep both
                // out of line), then the friends-list-open byte at +0xB86C.
                if (mbFriendsList && mpStateInterface->GetAccessPointers()->GetGuiCache()->IsFriendsListOpen())
                    mFriendsList.Close();                                      // @0x8247BB74
                break;
            case 205:   // GuiEventMiniMapSwitch -> the satnav show / hide record + the satnav mirror
            {
                // DWARF cpp:551; ARTIST 0x8247BB7C reads the visible byte at 0(r23).
                const GuiEventMiniMapSwitch* lpMiniMapSwitch = reinterpret_cast<const GuiEventMiniMapSwitch*>(lpEvent);
                GuiEventShowHideSatNav lShowHideSatNav;   // :554
                lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, lpMiniMapSwitch->mbVisible, 0.0f);
                mpStateInterface->OutputViewState(lShowHideSatNav);
                if (mbSatNav)
                {
                    mSatNavComponent.RecvEvent(&lShowHideSatNav, 213);
                }
                break;
            }
            case 206:
                ProcessBoostInfo(lpEvent);                                     // @0x8247BBC0
                break;
            case 218:
            case 364: case 365: case 367: case 368:
            case 382: case 383: case 384: case 385: case 386: case 387:
            case 388: case 389: case 390: case 391: case 394:
            case 400: case 401:
                // X360 0x8247C008 -- the whole boost-message event family routes through the manager with the LIVE event id. There is
                // NO mbBoostMessages gate here; only the per-frame Update below is gated.
                CGS_ASSERT_AT(mpCache != 0, "mpCache != NULL", CGS_ARTIST_FILE, 595);   // cpp:595 (non-gating)
                mBoostMessageManager.RecvEvent(lpEvent, liEventId, mpCache);
                break;
            case 6:      // controller input pressed
            {
                // DWARF cpp:602 lInputEvent, a by-value record: ARTIST 0x8247BBC8 / 0x8247BBD4 copy the 8 bytes (`ld ; std`) before the
                // gates and pass the copy's address to HandleControllerInput (0x8247BBEC); the queue hands out the payload.
                CgsGui::GuiEventControllerInputPressed lInputEvent =
                    *reinterpret_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent);
                if (mbFriendsList && !mpCache->IsInJunkyard())                 // lbz +0x4B57 (DWARF mbIsInJunkyard)
                    mFriendsList.HandleControllerInput(&lInputEvent);
                break;
            }
            case 226:
                {
                    GuiViewEventFontRotateDefault lEvent;                      // :619
                    mpStateInterface->OutputViewState(lEvent);
                }
                break;
            case 227:
                {
                    GuiViewEventFontEffectRotateDefault lEvent;                // :626
                    mpStateInterface->OutputViewState(lEvent);
                }
                break;
            case 333:   // GuiEventRoadRuleEnter
                if (mbRoadRuleComponent)
                {
                    // DWARF cpp:645; ARTIST 0x8247C050 passes the record cursor in r4.
                    const GuiEventRoadRuleEnter* lpRREvent = reinterpret_cast<const GuiEventRoadRuleEnter*>(lpEvent);
                    mRoadRuleComponent.HandleEnterRoadEvent(lpRREvent);
                }
                break;
            case 335:   // road-rule begin { ScoreType }
                if (mbRoadRuleComponent)
                {
                    // DWARF cpp:655; ARTIST 0x8247C070 reads the score type at 0(r23).
                    const GuiEventRoadRuleBegin* lpRRBeginEvent = reinterpret_cast<const GuiEventRoadRuleBegin*>(lpEvent);
                    mRoadRuleComponent.HandleRoadRuleBegin(lpRRBeginEvent->meRuleType);
                }
                break;
            case 339:   // GuiEventRoadRuleUpdateTargetScores
                if (mbRoadRuleComponent)
                {
                    // DWARF cpp:665; ARTIST 0x8247C088 tests the cursor, 0x8247C0A8 passes it in r4.
                    const GuiEventRoadRuleUpdateTargetScores* lpRRTargetUpdate =
                        reinterpret_cast<const GuiEventRoadRuleUpdateTargetScores*>(lpEvent);
                    CGS_ASSERT_AT(lpRRTargetUpdate != 0, "lpRRTargetUpdate", CGS_ARTIST_FILE, 669);   // cpp:669 (non-gating)
                    mRoadRuleComponent.HandleRoadRuleTargetUpdate(lpRRTargetUpdate);
                }
                break;
            case 336:   // GuiEventRoadRuleEnd
                if (mbRoadRuleComponent)
                    mRoadRuleComponent.HandleRoadRuleEnd(
                        reinterpret_cast<const GuiEventRoadRuleEnd*>(lpEvent));
                break;
            case 338:   // rule-time update
                if (mbRoadRuleComponent)
                {
                    // DWARF cpp:689; ARTIST 0x8247C0E4 / 0x8247C0F0 / 0x8247C0F8 read the time at 0, the multiplier at 0x10 and the
                    // crash score at 0xC of the record.
                    const GuiEventRoadRuleUpdate* lpRREvent = reinterpret_cast<const GuiEventRoadRuleUpdate*>(lpEvent);
                    mRoadRuleComponent.UpdateCurrentTime(lpRREvent->mfCurrentTimeElapsed);
                    mRoadRuleComponent.UpdateCurrentCrash(lpRREvent->mfCurrentCrash, lpRREvent->miCrashMultiplier);
                }
                break;
            case 340:   // road-rule leave { CgsID }
                if (mbRoadRuleComponent)
                {
                    // DWARF cpp:700; ARTIST 0x8247C128 loads the road id with one `ld r4, 0(r23)`.
                    const GuiEventRoadRuleLeave* lpRREvent = reinterpret_cast<const GuiEventRoadRuleLeave*>(lpEvent);
                    mRoadRuleComponent.HandleLeaveRoadEvent(lpRREvent->mRoadId);
                }
                break;
            case 341:   // GuiEventRoadRuleUpcomingRoads
                if (mbRoadRuleComponent)
                    mRoadRuleComponent.HandleUpcomingRoadEvent(
                        reinterpret_cast<const GuiEventRoadRuleUpcomingRoads*>(lpEvent));
                break;
            case 343:   // road-rule mode change { EActiveRoadRule }
                if (mbRoadRuleComponent)
                {
                    // DWARF cpp:719; ARTIST 0x8247C160 reads the rule at 0(r23).
                    const GuiEventRoadRuleChangeMode* lpRRChangeMode =
                        reinterpret_cast<const GuiEventRoadRuleChangeMode*>(lpEvent);
                    mRoadRuleComponent.SwitchModes(lpRRChangeMode->meScoreType);
                }
                break;
            case 101:
                if (mbFriendsList)
                {
                    // DWARF cpp:729; ARTIST 0x8247BC38 reads the count at 0(r23).
                    const GuiEventOnlineNumFriendsCount* lpFriendCount =
                        reinterpret_cast<const GuiEventOnlineNumFriendsCount*>(lpEvent);
                    mFriendsList.SetTotalFriends(lpFriendCount->miFriendCount);
                }
                break;
            case 103:
                if (mbFriendsList)
                    mFriendsList.RequestRefreshedData();                       // @0x8247BC54
                break;
            case 104:
                if (mbFriendsList && !mpCache->IsInJunkyard())                 // lbz +0x4B57
                {
                    mFriendsList.ReshowShortcuts();                            // @0x8247BC7C
                }
                break;
            case 102:
                if (mbFriendsList)
                {
                    mFriendsList.ProcessNewEntryData(reinterpret_cast<const GuiEventOnlineReceiveFriendInfo*>(lpEvent));
                }
                break;
            case 379:   // the HUD transin / transout pair (player engine state)
            {
                // DWARF cpp:766; ARTIST 0x8247C16C reads the engine state at 0(r23).
                // The compares are written constant-first, as the assert's own text is (ARTIST 0x8247B730 message
                // "( GuiPlayerEngineEvent::E_ENGINE_OFF == lpEngineChange->meNewEngineState ) || ..."); the XDK then keeps
                // ARTIST's branch to the reloaded test (0x8247C174 -> 0x8247C198), as in RaceMainHudState::UpdateRunning.
                const GuiPlayerEngineEvent* lpEngineChange = reinterpret_cast<const GuiPlayerEngineEvent*>(lpEvent);
                GuiEventShowHideSatNav lShowHideSatNav;   // :767
                CGS_ASSERT_AT(GuiPlayerEngineEvent::E_ENGINE_OFF == lpEngineChange->meNewEngineState ||
                              GuiPlayerEngineEvent::E_ENGINE_ON == lpEngineChange->meNewEngineState,
                              "( GuiPlayerEngineEvent::E_ENGINE_OFF == lpEngineChange->meNewEngineState )"
                              " || ( GuiPlayerEngineEvent::E_ENGINE_ON == lpEngineChange->meNewEngineState )",
                              CGS_ARTIST_FILE, 772);   // cpp:772
                if (GuiPlayerEngineEvent::E_ENGINE_OFF == lpEngineChange->meNewEngineState)
                {
                    mGeneralTransitionComponentApt.Run("transout");
                    mGeneralTransitionComponentFlapt.Run("transout");
                    {
                        GuiEventShowHideBoostBar lShowHideBoostBar;   // :781
                        lShowHideBoostBar.mbShow = false;
                        mpStateInterface->OutputViewState(lShowHideBoostBar);
                    }
                    lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, false, 0.0f);
                    mpStateInterface->OutputViewState(lShowHideSatNav);
                    mpStateInterface->OutputInternalState(lShowHideSatNav);
                }
                else if (GuiPlayerEngineEvent::E_ENGINE_ON == lpEngineChange->meNewEngineState)
                {
                    mGeneralTransitionComponentApt.Run("transin");
                    mGeneralTransitionComponentFlapt.Run("transin");
                    {
                        GuiEventShowHideBoostBar lShowHideBoostBar;   // :800
                        lShowHideBoostBar.mbShow = true;
                        mpStateInterface->OutputViewState(lShowHideBoostBar);
                    }
                    lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, true, 0.0f);
                    mpStateInterface->OutputViewState(lShowHideSatNav);
                    mpStateInterface->OutputInternalState(lShowHideSatNav);
                }
                // X360 @0x8247C238: the satnav mirror is OUTSIDE the if / else.
                if (mbSatNav)
                {
                    mSatNavComponent.RecvEvent(&lShowHideSatNav, 213);
                }
                break;
            }
            case 94:
                if (mbFriendsList)
                    mFriendsListChangeIcon.Hide();                             // @0x8247BCB0
                break;
            case 95:
                if (mbFriendsList)
                {
                    mFriendsList.EndWait();                                    // @0x8247BCC8
                }
                break;
            case 106:
                if (mbFriendsList && !mpCache->IsFriendsListOpen())
                    mFriendsListChangeIcon.AnimateIn();                        // @0x8247BCF0
                break;
            case 221:   // the black-bars / letterbox amount (f32)
            {
                // DWARF cpp:848; ARTIST 0x8247BCF8 loads the bar size with `lfs f0, 0(r23)`.
                const GuiEventSetBlackBars* lpBlackBarEvent = reinterpret_cast<const GuiEventSetBlackBars*>(lpEvent);
                if (mfBlackBarsCurrentValue != lpBlackBarEvent->lfSingleBarSize)
                {
                    GuiEventShowHideSatNav lShowHideSatNav;   // :851
                    // The visible arm is laid out first and runs only while the engine is ON (+0x4B20 == 1, ARTIST 0x8247BD10); the
                    // mirror below runs on the record either way (ARTIST 0x8247BDAC). DWARF's blocks :863 and :880 each hold the
                    // whole call set: each arm writes the pair itself.
                    if (lpBlackBarEvent->lfSingleBarSize < 0.0099999998f)   // 0x82002138
                    {
                        if (mpCache->GetPlayerEngineState() == GuiPlayerEngineEvent::E_ENGINE_ON)
                        {
                            mGeneralTransitionComponentApt.Run("visible");
                            mGeneralTransitionComponentFlapt.Run("visible");
                            GuiEventShowHideBoostBar lShowHideBoostBar;   // :863
                            lShowHideBoostBar.mbShow = true;
                            mpStateInterface->OutputViewState(lShowHideBoostBar);
                            lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, true, 0.0f);
                            mpStateInterface->OutputViewState(lShowHideSatNav);
                            mpStateInterface->OutputInternalState(lShowHideSatNav);
                        }
                    }
                    else
                    {
                        mGeneralTransitionComponentApt.Run("invisible");
                        mGeneralTransitionComponentFlapt.Run("invisible");
                        GuiEventShowHideBoostBar lShowHideBoostBar;   // :880
                        lShowHideBoostBar.mbShow = false;
                        mpStateInterface->OutputViewState(lShowHideBoostBar);
                        lShowHideSatNav.Construct(GuiEventShowHideSatNav::E_MAPTYPE_GPS, false, 0.0f);
                        mpStateInterface->OutputViewState(lShowHideSatNav);
                        mpStateInterface->OutputInternalState(lShowHideSatNav);
                    }
                    if (mbSatNav)
                    {
                        mSatNavComponent.RecvEvent(&lShowHideSatNav, 213);
                    }
                    mfBlackBarsCurrentValue = lpBlackBarEvent->lfSingleBarSize;
                }
                break;
            }
            case 222:   // the PP toggle
                if (mbB5Ident)
                {
                    // DWARF cpp:906; ARTIST 0x8247BDE0 tests the cursor, 0x8247BE00 reads the show byte at 0(r23).
                    const GuiEventTogglePictureParadise* lpPPToggle =
                        reinterpret_cast<const GuiEventTogglePictureParadise*>(lpEvent);
                    CGS_ASSERT_AT(lpPPToggle != 0, "lpPPToggle", CGS_ARTIST_FILE, 909);   // cpp:909 (non-gating)
                    if (lpPPToggle->mbShow == true)
                    {
                        mIdentAnimator.Run("transIn");
                        mbIdentRunning = true;
                        miNumIdentAnimations = 1;
                        mfNextIdentTransInTime = mpCache->GetTime() + 32.0f;   // 0x82013FA8
                    }
                    else
                    {
                        mIdentAnimator.Run("invisible");
                        mfNextIdentTransInTime = 0.0f;
                        mbIdentRunning = false;
                        miNumIdentAnimations = 0;
                    }
                }
                break;
            case 311:
            {
                // DWARF cpp:949; ARTIST 0x8247C268 / 0x8247C298 pass the record cursor in r4.
                const GuiEventJunctionInfo* lpJunctionInfo = reinterpret_cast<const GuiEventJunctionInfo*>(lpEvent);
                if (mbJunctionInfo)
                {
                    // r5 = the whole CgsID `ld cache+0x4AF8` (the ORIGINAL car id, RecEvent case 415's twin store).
                    mJunctionInfoComponent.HandleJunctionChange(lpJunctionInfo, mpCache->GetLocalPlayerOriginalCarId());
                    mDistrictMarker.SetHideCountyIcon(mJunctionInfoComponent.IsShowingStartHint());
                }
                if (mbOdometer)
                {
                    mOdometerComponent.HandleJunctionChange(lpJunctionInfo);
                }
                break;
            }
            case 314:
                if (mbOdometer)
                {
                    // DWARF cpp:970; ARTIST 0x8247C2AC passes the record cursor in r4.
                    const GuiEventDriveThruDiscovered* lpDriveThruDiscovered =
                        reinterpret_cast<const GuiEventDriveThruDiscovered*>(lpEvent);
                    mOdometerComponent.HandleDriveThruDiscovered(lpDriveThruDiscovered);
                }
                break;
            case 350:   // progression loaded { Profile*, ProgressionData* }
            {
                // DWARF cpp:979 / :980 / :981; ARTIST 0x8247C2BC / 0x8247C2C0 read the two pointers at 0 and 4 of the record.
                const GuiEventProgressionProfileData* lpProfileEvent =
                    reinterpret_cast<const GuiEventProgressionProfileData*>(lpEvent);
                BrnProgression::Profile* lpProfile = lpProfileEvent->mpProfile;
                const BrnProgression::ProgressionData* lpProgressionData = lpProfileEvent->mpProgressionData;

                // ARTIST 0x8247C2C4..0x8247C2D8: the profile's rank byte (+0x70, extsb) against the data's rank count (+0x14) sets the
                // junction-info panel's game-complete byte (+0x529B): DWARF's GetCurrentProgressionRank / GetProgressionRankCount
                // and the header-inline JunctionInfoComponent::SetGameComplete.
                // The compare is signed in both builds (ARTIST 0x8247C2D0 `cmpw`, the PS3 body 0x4698DC `cmpw` after `extsb` of the rank
                // byte and the raw word at +0x14), although DWARF types the count uint32_t: the count is read as an int.
                if (lpProfile->GetCurrentProgressionRank() == static_cast<s32>(lpProgressionData->GetProgressionRankCount()))
                    mJunctionInfoComponent.SetGameComplete(true);

                if (!mbCheckedForNewTrophyUnlocks)
                {
                    // The trophy-unlock scan, once per entry: the FIRST trophy whose car the profile owns, whose unlock sequence has not
                    // been seen and whose car has not had its own unlock sequence shown is raised as GUI 375
                    // (GuiEventTrophyCarUnlock: {16, 375, 16} + the 16-byte record, channel 40).
                    u32 luTrophyUnlockCount = lpProgressionData->GetTrophyUnlockCount();   // :995
                    for (u32 luTrophyIndex = 0; luTrophyIndex < luTrophyUnlockCount; ++luTrophyIndex)   // :996
                    {
                        const BrnProgression::TrophyUnlockData* lpCurrentTrophyUnlockData =
                            lpProgressionData->GetTrophyUnlock(luTrophyIndex);   // :1001
                        CGS_ASSERT_AT(lpCurrentTrophyUnlockData, "lpCurrentTrophyUnlockData", CGS_ARTIST_FILE, 1003);   // 0x8205C1DC
                        CgsID lUnlockCarID = lpCurrentTrophyUnlockData->GetCarUnlockID();   // :1004
                        if (lUnlockCarID != 0)
                        {
                            const BrnProgression::TrophyUnlockData::UnlockType leUnlockType =
                                lpCurrentTrophyUnlockData->GetUnlockType();   // :1009
                            BrnProgression::CarData* lpCarData = lpProfile->FindCar(lUnlockCarID);   // :1011
                            if (!lpProfile->GetSeenTrophyUnlockSequence(leUnlockType)
                                && lpCarData != 0
                                && !lpCarData->WasUnlockSequenceAlreadyShown())
                            {
                                GuiEventTrophyCarUnlock lTrophyCarUnlockEvent;   // :1019
                                lTrophyCarUnlockEvent.meUnlockType = leUnlockType;
                                lTrophyCarUnlockEvent.mTrophyCarID = lUnlockCarID;
                                mpStateInterface->OutputGuiEvent(lTrophyCarUnlockEvent);
                                break;
                            }
                        }
                    }
                    mbCheckedForNewTrophyUnlocks = true;
                }
                break;
            }
            default:
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        // ---- the per-frame component ticks (X360 @0x8247C3CC..0x8247C62C) --------------
        if (mbDistrictMarker)
        {
            // The marker's own per-frame method: an ICF fold of an EMPTY body on console (0x8284CB38, `{ ; }`) -- do NOT
            // reconstruct a collision call here. Then the county / district refresh off the cache's latest GuiEventChangeDistrict
            // record: consume it when it is fresh, OR re-run it when this state's own refresh is armed (the OnEnter +0x8AC latch) and
            // the district is valid; hand the record back through RecEvent(169) with the consumed byte set, and disarm.
            mDistrictMarker.Update();

            GuiEventChangeDistrict lDistrictChange = mpCache->GetDistrictEvent();   // :1059
            if (!lDistrictChange.mu8Consumed ||
                (mbFirstFrame && lDistrictChange.meDistrict != BrnWorld::E_DISTRICT_INVALID))
            {
                mDistrictMarker.SetCounty(static_cast<BrnWorld::ECounty>(lDistrictChange.meCounty));
                mDistrictMarker.SetDistrict(static_cast<BrnWorld::EDistrict>(lDistrictChange.meDistrict));
                lDistrictChange.mu8Consumed = 1;
                mpCache->RecEvent(&lDistrictChange, 169, static_cast<s32>(sizeof(lDistrictChange)));
                mbFirstFrame = false;
            }
        }
        if (mbSatNav)
        {
            mSatNavComponent.Update();   // [H3b] X360 UpdateRunning tail
        }
        if (mbBoostMessages)
        {
            // X360 @0x8247C4A0..0x8247C4AC: Update(+0x8B0, cache->mfTimeStep, IsShowtimeGameMode(mode)) -- in the showtime modes
            // (2 / 0x10) the manager runs ONLY its showtime ticker.
            mBoostMessageManager.Update(mpCache->GetTimeStep(),
                                        BrnGameState::GameStateModuleIO::IsShowtimeGameMode(mpCache->GetGameMode()));
        }
        if (mbHudMessages)
        {
            // This is the tick that RETIRES a shown message (InGameMessagesComponent::Update, X360 @0x8247C4C0).
            mHudMessageComponent.Update();
        }
        if (mbFriendsList)
        {
            mFriendsList.Update();
        }
        if (mbRoadRuleComponent)
        {
            mRoadRuleComponent.Update(mpCache->GetTime());   // [H2] the per-frame crash-score / leader tick (X360 @0x8247C528)
        }
        if (mbOdometer)
        {
            mOdometerComponent.Update();   // [H1] the per-frame mileage/flash tick
        }
        if (mbB5Ident && mbIdentRunning)
        {
            if (mpCache->GetTime() > mfNextIdentTransInTime)
            {
                mIdentAnimator.Run("invisible");
                mIdentAnimator.Run("transIn");
                ++miNumIdentAnimations;
                // ARTIST 0x8247C5E0..0x8247C5F4: Min(count * 20.0f, 300.0f) through `fsel` (constants 0x8205B058 / 0x8205B05C), then
                // time + duration + 12.0f (0x8205B054). DWARF :1119 lfNextIntervalDuration, call list rw::math::fpu::Min<float>.
                f32 lfNextIntervalDuration = rw::math::fpu::Min<float>(miNumIdentAnimations * 20.0f, 300.0f);
                mfNextIdentTransInTime = mpCache->GetTime() + lfNextIntervalDuration + 12.0f;
            }
        }
    }

    // =======================================================================
    //  UpdatePermenant  @ 0x824810F0 -- every frame, all phases
    // =======================================================================
    void FBurnMainHudState::UpdatePermenant()
    {
        const CgsModule::Event* lpEvent;   // DWARF cpp:1945
        s32 liEventSize;                   // DWARF cpp:1946
        s32 liEventId;                     // DWARF cpp:1947
        // ARTIST 0x82481100..0x8248110C and 0x82481210..0x82481220 reload the queue pointer (this + 0x18) at each call
        // and test nothing before the first GetFirstEvent: no null guard.
        liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            // The records are the payload (CgsModule::Event is the byte cursor): GuiEventShowHideHud is `u8 maData[1]`,
            // GuiEventGameCompleted `u8 maData[2]` (id 309, size 2: ARTIST 0x824811B4 / 0x824811C0 test byte 0 == 1 and
            // byte 1 == 0), GuiPlayerCrashingStateChangeEvent one s32 (0x824811DC `lwz r11,0(r30)`).
            switch (liEventId)
            {
            case 21:
                // ARTIST 0x824811A4..0x824811AC passes the event cursor (r30) unchanged; ProcessAptEvents (0x82475048)
                // reads it as the s32 record it is declared to take.
                ProcessAptEvents(reinterpret_cast<const s32*>(lpEvent));
                break;
            case 148:
            {
                const GuiEventShowHideHud* lpHideHudMsg = reinterpret_cast<const GuiEventShowHideHud*>(lpEvent);   // DWARF cpp:1963
                if (!lpHideHudMsg->mbShow)
                {
                    // ARTIST 0x82481160..0x82481178: the audio cue {2, 0, -1} (no HUD message), then PAUSE.
                    GuiAudioEvent lAudioTrigger;   // DWARF cpp:1967
                    lAudioTrigger.Construct(2, 0, -1);
                    mpStateInterface->OutputGuiEvent(lAudioTrigger);
                    SendStateEvent("PAUSE");
                }
                else
                {
                    // [H3b] the sat-nav events-filter re-arm (X360: pick by the mirrored enable byte).
                    if (!mbEventFilterEnabled)
                        DisableSatNavEventsFilter();
                    else
                        EnableSatNavEventsFilter();
                }
                break;
            }
            case 377:
            {
                const GuiPlayerCrashingStateChangeEvent* lpPlayerCrashingStateChangeEvent =
                    reinterpret_cast<const GuiPlayerCrashingStateChangeEvent*>(lpEvent);   // DWARF cpp:1982
                if (lpPlayerCrashingStateChangeEvent->meCurrentState == GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_START_CRASHED ||
                    lpPlayerCrashingStateChangeEvent->meCurrentState == GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_START_TAKEDOWN)
                {
                    if (mbFriendsList)
                        mFriendsList.SaveCurrentState();

                    SendStateEvent("START_CRASH");
                }
                break;
            }
            case 309:
            {
                const GuiEventGameCompleted* lpCompleteEvent = reinterpret_cast<const GuiEventGameCompleted*>(lpEvent);   // DWARF cpp:1998
                if (lpCompleteEvent->mbComplete == true && lpCompleteEvent->mbCompletionSequenceShown == false)
                    SendStateEvent("PAUSE");
                break;
            }
            default:
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        if (mbRoadRuleComponent && mpCache != 0)
        {
            // [H2] X360 @0x82481248: `lvx128 v1, cache, 0x4AE0` -- the world-camera
            // vector (the operand Hex-Rays drops; taken from the asm) into
            // UpdateRoadSignDistances.
            mRoadRuleComponent.UpdateRoadSignDistances(mpCache->GetPlayerInfo()->mv3PlayerCarPosition);
        }
        // ARTIST 0x82481258..0x82481294: the invite flag is stored only with a cache, UpdateAptVariables runs either way.
        if (mbFriendsList)
        {
            if (mpCache != 0)
                mFriendsList.SetCanSendInvites(GuiCache_GetGameModeType(mpCache) == -1);
            mFriendsList.UpdateAptVariables();
        }
    }

    // =======================================================================
    //  ProcessAptEvents  @ 0x82475048
    // =======================================================================
    void FBurnMainHudState::ProcessAptEvents(const s32* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0, "Invalid event passed to FBurnMainHudState::ProcessAptEvents", CGS_ARTIST_FILE, 1659);   // cpp:1659

        if (lpEvent[0] == 1)
        {
            if (mbSatNav)
            {
                // [H3b] X360: forward the apt trigger record itself (id 21).
                mSatNavComponent.RecvEvent(
                    reinterpret_cast<const CgsModule::Event*>(lpEvent), 21);
            }
            if (mbDistrictMarker)
            {
                mDistrictMarker.Update();   // [H1] ICF-folded empty on X360 (see the TU)
            }
            if (mbJunctionInfo)
            {
                // [H1] X360 type-1 arm: Refresh(the payload's component-name pointer).
                mJunctionInfoComponent.Refresh(
                    reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent)
                        ->mpacComponentName);
            }
        }
        else if (lpEvent[0] == 4)
        {
            // [H1] The event-21 record on this host IS the native-width
            // CgsGui::GuiEventAptTriggerPayload (CgsAptCommunicator.h -- the same typed
            // read GuiCache::RecEvent case 21 already does). The X360 reads the name as
            // "payload word 2" because that is where the 32-bit record's pointer lands;
            // this TU's old same-slot arithmetic read ([2] of 8-byte slots == +16) landed
            // on muComponentNameHash on x64 -- a garbage pointer had any type-4 trigger
            // ever fired. By-name is both the house rule and the fix.
            const CgsGui::GuiEventAptTriggerPayload* lpTrigger =
                reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent);
            const char* lpacClipName = lpTrigger->mpacComponentName;

            if (mbRoadRuleComponent && lpacClipName != 0 &&
                std::strcmp(lpacClipName, "RoadRule_mc") == 0)
            {
                // [H2] X360 @0x82475048 type-4 RoadRule arm: TransitionComplete(payload
                // word 1 == miUniqueId -- the frame-trigger label id).
                mRoadRuleComponent.TransitionComplete(lpTrigger->miUniqueId);
            }
            else if (mbHudMessages && lpacClipName != 0 &&
                     std::strcmp(lpacClipName, "hudMessages_mc") == 0)
            {
                // [H1] The round-3 InGameMessages TU carries EndTransition -- the old
                // "Slice B" deferral here was stale.
                mHudMessageComponent.EndTransition();
            }
            else if (mbDistrictMarker)
            {
                // [H1] X360 else-arm: county first (no name), then district (name).
                mDistrictMarker.ProcessCountyTransitionComplete(0);
                mDistrictMarker.ProcessDistrictTransitionComplete(lpacClipName);
            }
        }

        if (mbBoostMessages)
        {
            CGS_ASSERT_AT(mpCache != 0, "mpCache != NULL", CGS_ARTIST_FILE, 1807);   // cpp:1807
            // X360 ProcessAptEvents @0x8247525C: RecvEvent(+0x8B0, lpEvent, 21,
            // mpCache). Id 21 is the apt-trigger record the manager's switch
            // deliberately ignores (its jump table starts at 206) -- the call is made
            // and falls through to default, exactly as shipped.
            mBoostMessageManager.RecvEvent(reinterpret_cast<const CgsModule::Event*>(lpEvent),
                                     21, mpCache);
        }
    }

    // =======================================================================
    //  ProcessBoostInfo  @ 0x82474F60
    // =======================================================================
    void FBurnMainHudState::ProcessBoostInfo(const void* lpEvent)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0, "Invalid event", CGS_ARTIST_FILE, 1631);   // cpp:1631
        if (mbBoostMessages)
        {
            CGS_ASSERT_AT(mpCache != 0, "mpCache != NULL", CGS_ARTIST_FILE, 1639);   // cpp:1639
            // X360 ProcessBoostInfo @0x8247502C: RecvEvent(+0x8B0, lpEvent, 206,
            // mpCache) -- the boost-type latch that tints every posted message.
            mBoostMessageManager.RecvEvent(static_cast<const CgsModule::Event*>(lpEvent),
                                     206, mpCache);
        }
    }

    // =======================================================================
    //  UpdateSatNav  @ 0x82475268
    // =======================================================================
    void FBurnMainHudState::UpdateSatNav(const void* lpEvent, s32 liEventId)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != 0, " invalid event passed ", CGS_ARTIST_FILE, 1828);   // cpp:1828
        if (mbSatNav)
        {
            mSatNavComponent.RecvEvent(
                reinterpret_cast<const CgsModule::Event*>(lpEvent), liEventId);
        }
    }

    // =======================================================================
    //  EnableSatNavEventsFilter  @ 0x8247CAE8 / DisableSatNavEventsFilter @ 0x8247CB80
    // =======================================================================
    // The id-204 GuiEventEnableSatNavIcons records: enable posts {displayType 0,
    // modeFilter = meSatNavEventFilter, show 1} on the view-state AND internal-state
    // channels (41 + 40); disable posts {displayType 5 (COUNT == none), modeFilter 6,
    // show 0} on the view-state channel only. 24-byte records: {12, 204, 12} head +
    // the 12-byte payload.
    void FBurnMainHudState::EnableSatNavEventsFilter()
    {
        // DWARF local cpp:2237; the view and the gui-out channels (41, 40).
        GuiEventEnableSatNavIcons lDrawEventIcons;
        lDrawEventIcons.mbIconsEnabled    = true;
        lDrawEventIcons.meIconDisplayType = GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_OFFLINE_EVENTS;
        lDrawEventIcons.meModeToFilter    = meSatNavEventFilter;
        mpStateInterface->OutputViewState(lDrawEventIcons);
        mpStateInterface->OutputGuiEvent(lDrawEventIcons);
    }

    void FBurnMainHudState::DisableSatNavEventsFilter()
    {
        // DWARF local cpp:2261.
        GuiEventEnableSatNavIcons lDrawEventIcons;
        lDrawEventIcons.mbIconsEnabled    = false;
        lDrawEventIcons.meIconDisplayType = GuiEventEnableSatNavIcons::E_ICON_DISPLAY_TYPE_COUNT;
        lDrawEventIcons.meModeToFilter    = 6;
        mpStateInterface->OutputViewState(lDrawEventIcons);
    }
}
