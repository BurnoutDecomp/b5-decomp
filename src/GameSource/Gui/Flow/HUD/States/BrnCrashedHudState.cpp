// Crash HUD lifecycle and offline presentation, recovered from ARTIST.
#include "GameSource/Replays/BrnReplayGuiModuleStaticLayout.h"
#include "GameSource/Replays/Serialisers/BrnReplayGuiModuleSerialiser.h"
#include "GameSource/Gui/Flow/HUD/States/BrnCrashedHudState.h"
#include "GameShared/GameClasses/Containers/CgsHash.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h"
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"
#include "GameSource/Gui/Events/BrnGuiChallengeEvents.h"                // GuiChallengeStartEvent
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"            // GuiEventControllerInputPressed / Released
#include "GameSource/Input/GameInputActions.h"                            // E_GAMEINPUTACTIONS_GUI_SELECT
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"  // CgsDev::Message (the crash-state print filter)
#include "GameSource/Gui/BrnGuiShared.h"   // gGuiResourceIdentifier / EGuiResourceId
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"
#include "GameSource/Gui/Flapt/BrnFlaptManager.h"
#include "GameSource/Gui/Flapt/BrnFlaptFileRef.h"
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipInstance.h"
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptComponentUtils.h"
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                     // GuiEventTickerClearMessages / GuiEventTickerCustomMessage
#include "GameSource/Gui/BrnGuiFreeburnChallengeManager.h"                // FreeburnChallengeManager
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEventWrapper
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                   // CgsCore::SnPrintf
#include "GameShared/GameClasses/Development/CgsStrStream.h"              // CgsDev::StrStream (the streamed asserts)
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"           // CgsLanguage::LanguageManager
#include "SharedClasses/DataLists/ChallengeList.h"                        // BrnResource::ChallengeList
#include "SharedClasses/DataLists/ChallengeListEntry.h"                   // BrnResource::ChallengeListEntry(Action)
#include <cstring>
namespace BrnGui {
namespace {
    typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/States/BrnCrashedHudState.cpp"
}
const s32 CrashedHudState::maiEventToObserve[21] =
{
      5,   6,   7,  21,  64, 377, 154, 156, 148, 320, 291,
    140, 325, 574, 576, 578, 581, 573, 579, 547, 309,
};
const s32 CrashedHudState::miNumEventsObserved = 21;

// =======================================================================
//  The static .rdata resource table @0x82F263A0 (count @0x82F263C0)
// =======================================================================
// Read straight out of the XEX image; see the header for the two-instruction address decode and
// for why the table's extent is self-confirming (four 8-byte tuples ending exactly where the
// count word begins, and that word reads 4).
//
// Each id is named via off_82F278E0[id], the same name table the CrashedStuntHudState,
// FBurnMainHudState and RaceMainHudState recoveries used -- re-checked here by resolving the
// stunt state's OWN first entry through it: id 194 comes back "B5CrashedStuntHud", which is
// what that already-committed table says it is. All four entries are type 7 ==
// E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE.
//
// ⭐ The list is the CrashedStunt one with ONE entry different -- 193 B5CrashedHud in place of
// 194 B5CrashedStuntHud -- which is the shape you would expect of two crash screens that share
// their messages, helper components and button glyphs and differ only in their own movie. Two
// independently-decoded tables agreeing on three of four entries is a further check that the
// address decode is right.
CgsGui::sResourceTuple       CrashedHudState::maResourcesToLoad[] =
{
    { 193u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5CrashedHud
    {  38u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5CrashedHudMessages
    {  63u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5HelperComponents
    {  61u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5ControllerButtons
};
u32       CrashedHudState::muNumResourcesToLoad = 4;

// The class statics DWARF lists for this header (cpp lines in the header comments). The name arrays' sizes are the
// literals' own (OnEnter's strings, 20/16/16/19/19/16/16/16/12/13/11 with the NUL).
const char  CrashedHudState::macHudMessagesName[20]                  = "crashHudMessages_mc";
const char  CrashedHudState::macImpactTimePageChangerName[16]        = "ImpactOption_mc";
const char  CrashedHudState::macImpactTimeButtonName[16]             = "ImpactButton_mc";
const char  CrashedHudState::macShowTimeButton1Name[19]              = "ShowTimeButton1_mc";
const char  CrashedHudState::macShowTimeButton2Name[19]              = "ShowTimeButton2_mc";
const char  CrashedHudState::macShowTimeAnimatorName[16]             = "ShowHideComp_mc";
const char  CrashedHudState::macMudAnimatorName[16]                  = "DirtAnimator_mc";
const char  CrashedHudState::macMugShotComponentName[16]             = "CrashMugShot_mc";
const char  CrashedHudState::KAC_MUGSHOT_COMPONENT_GAMERTAG_NAME[12] = "Gamertag_mc";
const char  CrashedHudState::KAC_SKIP_PROMPT_ANIM_NAME[13]           = "skipAnim_cpt";
const char  CrashedHudState::KAC_SKIP_PROMPT_HELP_NAME[11]           = "skipButton";

// ARTIST .data 0x82F263C4 (the pointer variable, loaded from memory by OnEnter), 0x82F263C8 (6 rows of 6 words; rows
// 3..5 are zero), 0x82F26458 and 0x82F26470 (6 words each); the strings are read from the image.
const char* CrashedHudState::KPC_ROAD_RULE_SHOT_COMPONENT_NAME = "CrashRoadRuleShot_mc";
const char* CrashedHudState::KAAPC_MUGSHOT_FRAME_LABELS[6][6] =
{
    { 0, "TdVicStart", "TdVicClick", 0,            "invisible", "invisible" },
    { 0, "EMVicStart", "EMVicClick", 0,            "invisible", "invisible" },
    { 0, "PbAggStart", 0,            "PbAggClick", "invisible", "invisible" },
    { 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0 },
};
const char* CrashedHudState::KAPC_MUGSHOT_STRING_IDS_CAPTURING[6] =
{ "MUGSHOT_SENDING_TO", "EVENT_MUGSHOT_SENDING_TO", "", "", "", "" };
const char* CrashedHudState::KAPC_MUGSHOT_STRING_IDS_TAKE[6] =
{ "MUGSHOT_CAPTURED", "EVENT_MUGSHOT_CAPTURED", "", "", "", "" };

    // @ 0x82473780 -- hash the component name and append it to the expected-apt-component id list.
    // DWARF declares this void; the X360 leaves the hash in r3 (the id it just stored). The
    // observable effect is the store into mauExpectedComponentIds[count] + count++.
    void CrashedHudState::SetExpectedComponent(const char* lpacComponentName)
    {
        CGS_ASSERT_STREAM_AT(muNumExpectedComponents < KU_MAX_INIT_COMPONENTS_NUM, "No space for new expected component", "..\\..\\..\\GameSource\\Gui/Flow/HUD/States/BrnCrashedHudState.h", 291);


        // X360: inline strlen (char* walk to the NUL) then CalculateHash(name, len).
        const s32 liLength = static_cast<s32>(std::strlen(lpacComponentName));
        const u32 luHash = CgsContainers::CgsHash::CalculateHash(
            const_cast<char*>(lpacComponentName), liLength);

        mauExpectedComponentIds[muNumExpectedComponents] = luHash;
        ++muNumExpectedComponents;
    }

    // @ 0x82473868 -- switch the impact-time apt page to "SteerWreck" and show the LTHUMB glyph.
    void CrashedHudState::EnterSteerWreckScreen()
    {
        mImpactTimePageChanger.AddOutputAptViewState("apt_Transition", "SteerWreck", false); // this+0x4B8
        mImpactTimeButton.SetButton(ButtonIconComponent::E_PADBUTTON_LTHUMB,
                                     ButtonIconComponent::E_PADBUTTON_STATE_ACTIVE);          // this+0x544, (13, 0)
    }

    // @ 0x824738C0 -- switch the impact-time apt page to "ImpactTime" and show the SELECT glyph.
    void CrashedHudState::EnterImpactTimeScreen()
    {
        mImpactTimePageChanger.AddOutputAptViewState("apt_Transition", "ImpactTime", false); // this+0x4B8
        mImpactTimeButton.SetButton(ButtonIconComponent::E_PADBUTTON_SELECT,
                                     ButtonIconComponent::E_PADBUTTON_STATE_ACTIVE);          // this+0x544, (4, 0)
    }

// ARTIST 0x82475DD0.
void CrashedHudState::OnEnter()
{
    meInternalState = E_CRASHINTERNALSTATE_GETCACHE;
    mbInImpactTime = false;
    mpCache = 0;
    CgsGui::GuiAccessPointers* lpAccess = mpStateInterface->GetAccessPointers();
    BrnFlapt::FlaptManager* lpFlapt = lpAccess->GetFlaptManager();
    BrnFlapt::FileRef lFile = lpFlapt->GetFile(BrnFlapt::E_FLAPTFILE_HUD);
    mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);
    mpStateInterface->GetAccessPointers()->GetSerialiser()->GetStaticLayout()->EndMessage();
    mCrashHudAnimator = lFile.GetRootMovieClip().FindChildMovieClip("CrashHUD_mc");
    mCrashHudAnimator.ResetTimeline();
    mHudMessageComponent.Construct(macHudMessagesName, mpStateInterface, 0);
    GuiCache* lpCache = mpStateInterface->GetAccessPointers()->GetGuiCache();
    mHudMessageComponent.SetInGameMessagesQueue(lpCache->GetInGameMessagesQueue());
    mHudMessageComponent.Prepare(macHudMessagesName, lFile);
    mImpactTimePageChanger.Construct(macImpactTimePageChangerName, mpStateInterface, 0);
    mImpactTimeButton.Construct(macImpactTimeButtonName, mpStateInterface, 0);
    mShowTimeButton1.Construct(macShowTimeButton1Name, mpStateInterface, 0);
    mShowTimeButton2.Construct(macShowTimeButton2Name, mpStateInterface, 0);
    mShowTimeAnimator.Construct(macShowTimeAnimatorName, mpStateInterface, 0);
    mMudAnimator.Construct(macMudAnimatorName, mpStateInterface, 0);
    mMugShotComponent.Construct(macMugShotComponentName, mpStateInterface, 0);
    mMugShotComponent.Prepare(macMugShotComponentName, lFile, 0);
    // ARTIST 0x82476100..0x8247615C: the three gamertag handle words are cleared, then
    // AttachToTextFieldComponent's result is copied over them (as RaceMainHudState::OnEnter does).
    mMugshotOpponentGamertag.SetInvalid();
    {
        mMugshotOpponentGamertag = AttachToTextFieldComponent(
            "Gamertag_txt", KAC_MUGSHOT_COMPONENT_GAMERTAG_NAME, macMugShotComponentName, lFile);
    }
    mRoadRuleShotComponent.RoadRuleShotComponent::Construct(KPC_ROAD_RULE_SHOT_COMPONENT_NAME, mpStateInterface, 0);
    mRoadRuleShotComponent.Prepare(KPC_ROAD_RULE_SHOT_COMPONENT_NAME, lFile);
    mSkipPromptAnimator.Construct(KAC_SKIP_PROMPT_ANIM_NAME, mpStateInterface, 0);
    mSkipPromptButton.Construct(KAC_SKIP_PROMPT_HELP_NAME, mpStateInterface, 0);
    mSkipPromptAnimator.Prepare(KAC_SKIP_PROMPT_ANIM_NAME, lFile, 0);
    mSkipPromptButton.Prepare(KAC_SKIP_PROMPT_HELP_NAME, lFile);
    mbSkipPrompt = false;
    mbCrashIsSkippable = false;
    mbHudMessages = true;
    mbImpactTimer = true;
    mbShowTime = true;
    mbBoostBar = true;
}

// ARTIST 0x8247D308.
void CrashedHudState::OnLeave()
{
    // DWARF (_compile/BrnGuiHUDUnity.cpp): MovieClipRef::ResetTimeline and
    // InGameMessagesQueue::ClearPending inlined.
    mCrashHudAnimator.ResetTimeline();
    mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
    mpStateInterface->PlayAptMovie("", 1);
    if (mpCache)
    {
        mpCache->GetInGameMessagesQueue()->ClearPending();
    }
}

// ARTIST 0x82481B88: advance through ready phases within the same update.
void CrashedHudState::Update()
{
    mbInImpactTime = false;
    switch (meInternalState)
    {
    case E_CRASHINTERNALSTATE_GETCACHE:
        UpdateGetCache();
    case E_CRASHINTERNALSTATE_LOADING:
        meInternalState = E_CRASHINTERNALSTATE_LOADING;
        if (!UpdateLoading()) break;
    case E_CRASHINTERNALSTATE_WF_INIT:
        meInternalState = E_CRASHINTERNALSTATE_WF_INIT;
        if (!UpdateWFInit()) break;
    case E_CRASHINTERNALSTATE_SETUPSTATE:
        meInternalState = E_CRASHINTERNALSTATE_SETUPSTATE;
        if (!UpdateSetupState()) break;
    case E_CRASHINTERNALSTATE_RUNNING:
        meInternalState = E_CRASHINTERNALSTATE_RUNNING;
        UpdateRunning();
        break;
    case E_CRASHINTERNALSTATE_IDLE:
        meInternalState = E_CRASHINTERNALSTATE_IDLE;
        break;
    default:
        CGS_FAIL_STREAM_AT("Should never call update in the following state" << meInternalState, CGS_ARTIST_FILE, 337);
        break;
    }
    UpdatePermenant();
    mpInGuiEventQueue->Clear();
}

// ARTIST 0x82476698.
void CrashedHudState::UpdateGetCache()
{

    const CgsModule::Event* lpEvent;   // DWARF cpp:351 / :352 / :353
    s32 liEventSize;
    s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
    CGS_ASSERT_AT(mpCache == 0, "mpCache == NULL", CGS_ARTIST_FILE, 367);
    while (lpEvent != 0)
    {
        if (liEventId == 64)
        {
            // DWARF local lpCacheEvent (cpp:364): the pointer is read from the record at each use (ARTIST 0x82476728 /
            // 0x8247679C load it twice).
            const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);
            CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0, "Invalid cache in CrashedHudState::Update", CGS_ARTIST_FILE, 374);
            mpCache = lpCacheEvent->mpCachePointer;
            break;
        }
        liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }
    CGS_ASSERT_AT(mpCache != 0, "mpCache != NULL", CGS_ARTIST_FILE, 382);
}

// ARTIST 0x8247CE98.
bool CrashedHudState::UpdateLoading()
{
    bool lbReturnValue = false;   // DWARF local

    if (mpCache != 0)
    {
        if (mbHudMessages)
        {
            mHudMessageComponent.SetController(mpCache->GetHudMessageController());
            mHudMessageComponent.SetDirector(mpCache->GetHudMessageDirector());
            mHudMessageComponent.SetGameMode(static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(mpCache->GetGameMode()));
        }

        if (mpCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
        {
            // The movie name comes from the resource-name table (ARTIST `lwz r4, 0x304(r11)` off
            // gGuiResourceIdentifier).
            mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_HUD_CRASHED], 1);
            SetExpectedAptComponentList();
            lbReturnValue = true;
        }
    }

    return lbReturnValue;
}

// ARTIST 0x824753A8 / 0x82475428.
bool CrashedHudState::UpdateWFInit()
{
    bool lbReturnValue = false;   // DWARF local

    CGS_ASSERT_AT(mpCache != 0, "mpCache", CGS_ARTIST_FILE, 447);

    if (mpCache->AreAllAptComponentsInitialised(E_GUIFLOW_HUD))
    {
        lbReturnValue = true;
    }

    return lbReturnValue;
}
void CrashedHudState::SetExpectedAptComponentList()
{
    ClearExpectedComponent();
    SetExpectedComponent(mImpactTimePageChanger.GetName());
    SetExpectedComponent(mImpactTimeButton.GetName());
    SetExpectedComponent(mShowTimeButton1.GetName());
    SetExpectedComponent(mShowTimeButton2.GetName());
    CGS_ASSERT_AT(muNumExpectedComponents <= KU_MAX_INIT_COMPONENTS_NUM, "muNumExpectedComponents <= KU_MAX_INIT_COMPONENTS_NUM", CGS_ARTIST_FILE, 1039);
    mpCache->SetExpectedAptComponentList(E_GUIFLOW_HUD, mauExpectedComponentIds, muNumExpectedComponents);
}

// ARTIST 0x8247CF60. The flags, the crash-state switch, the boost bar, the impact-time, show-time and road-rule-shot
// panels, the skip prompt, and the HUD messaging flag of the cache, in the PS3 line table's order (cpp:459..:577).
bool CrashedHudState::UpdateSetupState()
{
    CGS_ASSERT_STREAM_AT(mpCache != 0, "Cache pointer should be valid by now as its used in the WFInit stage", CGS_ARTIST_FILE, 468);

    mbBoostBar = false;
    mbShowTime = false;
    mbSkipPrompt = false;
    mbHudMessages = true;

    GuiPlayerCrashingStateChangeEvent::CrashBarState leCrashState = mpCache->GetCurrentCrashState();   // DWARF cpp:470
    switch (leCrashState)
    {
    case GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_START_CRASHED:
        mbImpactTimer = true;
        break;

    case GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_START_TAKEDOWN:
        mbImpactTimer = false;
        break;

    default:
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Invalid crash state : " << leCrashState << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Todo :: RG : Handle these edge cases.\n";
        }
        mbImpactTimer = true;
        break;
    }

    if (mbBoostBar)
    {
        GuiEventShowHideBoostBar lShowHideBoostBar;   // DWARF cpp:502
        lShowHideBoostBar.mbShow = true;
        mpStateInterface->OutputViewState(lShowHideBoostBar);
    }
    else
    {
        GuiEventShowHideBoostBar lShowHideBoostBar;   // DWARF cpp:508
        lShowHideBoostBar.mbShow = false;
        mpStateInterface->OutputViewState(lShowHideBoostBar);
    }

    if (mbImpactTimer)
    {
        if (mbInImpactTime)
        {
            EnterSteerWreckScreen();
        }
        else
        {
            EnterImpactTimeScreen();
        }
    }
    else
    {
        EnterImpactInvisible();
    }

    if (mbShowTime)
    {
        mShowTimeAnimator.Run("Visible");
        mShowTimeButton1.SetButton(ButtonIconComponent::E_PADBUTTON_LSHOULDER, ButtonIconComponent::E_PADBUTTON_STATE_ACTIVE);
        mShowTimeButton2.SetButton(ButtonIconComponent::E_PADBUTTON_RSHOULDER, ButtonIconComponent::E_PADBUTTON_STATE_ACTIVE);
    }
    else
    {
        mShowTimeAnimator.Run("Invisible");
        mShowTimeButton1.SetButton(ButtonIconComponent::E_PADBUTTON_INVISIBLE, ButtonIconComponent::E_PADBUTTON_STATE_ACTIVE);
        mShowTimeButton2.SetButton(ButtonIconComponent::E_PADBUTTON_INVISIBLE, ButtonIconComponent::E_PADBUTTON_STATE_ACTIVE);
    }

    if (mpCache->mbRoadRuleShotActive)
    {
        // DWARF cpp:546; GetOnlinePlayerInfo's scan is inlined (0x8247D1B0..0x8247D200).
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpOpponentStatusData =
            mpCache->GetOnlinePlayerInfo(static_cast< ::EActiveRaceCarIndex>(mpCache->GetRoadRuleShotOpponentARCI()));
        CGS_ASSERT_AT(lpOpponentStatusData != 0, "lpOpponentStatusData != NULL", CGS_ARTIST_FILE, 556);

        mRoadRuleShotComponent.SetupComponent(
            RoadRuleShotComponent::E_PLAYER_STATE_CRASHING,
            mpCache->mbRoadRuleShotLocalPlayerNewRuler,
            lpOpponentStatusData->mPlayerName.GetPlayerName(), mpCache->mRoadRuleShotRoadId,
            mpCache->mbIsRoadRuleShotTime);
        if (mpCache->mbRoadRuleShotTaken)
        {
            mRoadRuleShotComponent.Snap(true);
        }
        else
        {
            mRoadRuleShotComponent.Show(true);
        }
    }

    if (mbSkipPrompt && mbCrashIsSkippable)
    {
        mSkipPromptAnimator.Run("transIn");
    }
    mSkipPromptButton.SetItem("$HUD_END_CRASH", FlaptButtonIconComponent::E_PADBUTTON_SELECT, FlaptButtonIconComponent::E_PADBUTTON_INVISIBLE, true);

    CGS_ASSERT_AT(mpCache != 0, "mpCache", CGS_ARTIST_FILE, 582);
    mpCache->SetHudMessagingActive(true);   // ARTIST 0x8247D2FC: stb 1, cache +0x407C

    return true;
}

// ARTIST 0x824767D8 (DWARF cpp:590, `bool`; the locals are lpEvent / liEventSize / liEventId / lbReturnValue, cpp:593..596).
bool CrashedHudState::UpdateRunning()
{
    bool lbReturnValue = false;

    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize); lpEvent != 0;
         liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
    {
        switch (liEventId)
        {
        case 21:
        {
            // DWARF local lpAptTrigger (cpp:624): ONLOAD is handled by UpdateWFInit, TRANSITION_COMPLETE of the
            // HUD message component ends its transition, anything else is reported (ARTIST 0x8247686C).
            const CgsGui::GuiEventAptTriggerPayload* lpAptTrigger =
                reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent);
            switch (lpAptTrigger->meEventType)
            {
            case CgsGui::GuiEventAptTrigger::E_APT_EVENT_ONLOAD:
                break;
            case CgsGui::GuiEventAptTrigger::E_APT_EVENT_TRANSITION_COMPLETE:
                if (mbHudMessages)
                {
                    if (std::strcmp(lpAptTrigger->mpacComponentName, macHudMessagesName) == 0)
                        mHudMessageComponent.EndTransition();
                }
                break;
            default:
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "Unexpected Apt Trigger in CrashedHudState::Update_Permenant\n";
                break;
            }
            break;
        }
        case 7:
        {
            const CgsGui::GuiEventControllerInputReleased* lpReleasedEvent =
                reinterpret_cast<const CgsGui::GuiEventControllerInputReleased*>(lpEvent);
            if (mbImpactTimer)
            {
                if (lpReleasedEvent->miButtonId == E_GAMEINPUTACTIONS_GUI_SELECT)
                    EnterImpactTimeScreen();
            }
            break;
        }
        case 6:
        {
            const CgsGui::GuiEventControllerInputPressed* lpPressedEvent =
                reinterpret_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent);
            if (mbImpactTimer)
            {
                if (lpPressedEvent->miButtonId == E_GAMEINPUTACTIONS_GUI_SELECT)
                    EnterSteerWreckScreen();
            }
            break;
        }
        case 140:
        {
            const GuiEventTriggerCrashMud* lpMudEvent = reinterpret_cast<const GuiEventTriggerCrashMud*>(lpEvent);
            // AnimationComponent::Run is header-inline (BrnAnimationComponent.h:64; DWARF lists it in UpdateRunning).
            if (lpMudEvent->meTriggerType == GuiEventTriggerCrashMud::E_TRIGGERTYPE_SHOW)
                mMudAnimator.Run("transin");
            else if (lpMudEvent->meTriggerType == GuiEventTriggerCrashMud::E_TRIGGERTYPE_HIDE)
                mMudAnimator.Run("invisible");
            break;
        }
        case 325:
            HandleMugshotEvent(reinterpret_cast<const GuiMugshotControlEvent*>(lpEvent));
            break;
        case 156:
            if (mbHudMessages)
                mHudMessageComponent.TerminateMessages();
            break;
        case 154:
            if (mbHudMessages)
                mHudMessageComponent.AddMessage(lpEvent);
            break;
        }
    }
    if (mbHudMessages)
        mHudMessageComponent.Update();
    return lbReturnValue;
}

// ARTIST 0x824754F8 (DWARF cpp:1053, local lpcFrameLabel cpp:1055): the frame label is looked up from the image type
// and the response before anything else.
void CrashedHudState::DoMugshot(const GuiMugshotControlEvent* lpEvent)
{
    using namespace BrnGameState::GameStateModuleIO;
    const char* lpcFrameLabel = KAAPC_MUGSHOT_FRAME_LABELS[lpEvent->meImageType][lpEvent->meResponse];
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint
            << "Setting a mugshot state (Crashed hud)\nImage type : "
            << static_cast<s32>(lpEvent->meImageType)
            << "\nMugshot response : " << static_cast<s32>(lpEvent->meResponse) << "\n";
    }
    if (lpcFrameLabel != 0)
    {
        mMugShotComponent.SetState(lpcFrameLabel);
        switch (lpEvent->meResponse)
        {
        case E_MUGSHOT_RESPONSE_CAPTURE:
        {
            const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpOpponent =
                mpCache->GetOnlinePlayerInfo(lpEvent->meOpponentARCI);
            mMugshotOpponentGamertag.SetLocalisedText(
                KAPC_MUGSHOT_STRING_IDS_CAPTURING[lpEvent->meImageType], 9, 1,
                lpOpponent->mPlayerName.GetPlayerName(), 0);
            break;
        }
        case E_MUGSHOT_RESPONSE_TAKE:
            mMugshotOpponentGamertag.SetLocalisedText(
                KAPC_MUGSHOT_STRING_IDS_TAKE[lpEvent->meImageType], 9);
            break;
        default:
            mMugshotOpponentGamertag.ClearText();
            break;
        }
    }
}

// ARTIST 0x824756A0 (DWARF cpp:1109; the two lpOpponentStatusData scopes are cpp:1115 / :1138): one arm per response,
// the opponent scan (GuiCache::GetOnlinePlayerInfo, inlined) repeated in the CAPTURE and SHOW arms.
void CrashedHudState::DoRoadRuleShot(const GuiMugshotControlEvent* lpEvent)
{
    using namespace BrnGameState::GameStateModuleIO;
    switch (lpEvent->meResponse)
    {
    case E_MUGSHOT_RESPONSE_CAPTURE:
    {
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpOpponentStatusData =
            mpCache->GetOnlinePlayerInfo(lpEvent->meOpponentARCI);
        if (lpOpponentStatusData != 0)
        {
            mRoadRuleShotComponent.SetupComponent(
                RoadRuleShotComponent::E_PLAYER_STATE_CRASHING, !lpEvent->mbLocalAggressor,
                lpOpponentStatusData->mPlayerName.GetPlayerName(), lpEvent->mRoadId,
                lpEvent->meImageType == E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT);
            mRoadRuleShotComponent.Show(false);
        }
        break;
    }
    case E_MUGSHOT_RESPONSE_TAKE:
        mRoadRuleShotComponent.Snap(false);
        break;
    case E_MUGSHOT_RESPONSE_SHOW:
    {
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpOpponentStatusData =
            mpCache->GetOnlinePlayerInfo(lpEvent->meOpponentARCI);
        if (lpOpponentStatusData != 0)
        {
            mRoadRuleShotComponent.SetupComponent(
                RoadRuleShotComponent::E_PLAYER_STATE_CRASHING, !lpEvent->mbLocalAggressor,
                lpOpponentStatusData->mPlayerName.GetPlayerName(), lpEvent->mRoadId,
                lpEvent->meImageType == E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT);
            mRoadRuleShotComponent.Snap(false);
        }
        break;
    }
    case E_MUGSHOT_RESPONSE_STOP_MY_MUGSHOT:
    case E_MUGSHOT_RESPONSE_STOP_THEIR_MUGSHOT:
        mRoadRuleShotComponent.Hide();
        break;
    default:
        break;
    }
}

// ARTIST 0x82476218 (DWARF cpp:1027); the response shutdown runs after the image-specific handler.
void CrashedHudState::HandleMugshotEvent(const GuiMugshotControlEvent* lpEvent)
{
    using namespace BrnGameState::GameStateModuleIO;
    if (lpEvent->meImageType == E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT ||
        lpEvent->meImageType == E_IMAGE_TYPE_ROAD_RULE_CRASH_MUGSHOT)
        DoRoadRuleShot(lpEvent);
    else
        DoMugshot(lpEvent);

    CGS_ASSERT_AT(mpCache != 0, "mpCache", CGS_ARTIST_FILE, 1071 /* ARTIST 0x82476280 */);
    if (IsOnlineFreeBurnLobby(mpCache->GetGameMode()) &&
        (lpEvent->meResponse == E_MUGSHOT_RESPONSE_STOP_MY_MUGSHOT ||
         lpEvent->meResponse == E_MUGSHOT_RESPONSE_STOP_THEIR_MUGSHOT))
    {
        mMugShotComponent.SetState("invisible");
        mMugshotOpponentGamertag.ClearText();
        mRoadRuleShotComponent.Hide();
    }
}

    // ARTIST 0x824812A0 (DWARF cpp:768). The locals are lpEvent / liEventSize / liEventId (cpp:771..773) and one typed
    // pointer per arm (lpCompleteEvent :784, lpCache :786, lpControllerEvent :799, lpPlayerCrashingStateChangeEvent :810,
    // lpHideHudMsg :822, lpChallengeEvent :839, lClearTicker :861 / :919, lpChallengeManager :870, lpSelectEvent :880).
    // The queue loop is the while form (the for form kept the XDK from inlining the access-pointer getters and
    // OutputGuiEvent as ARTIST does), and the case groups follow DWARF's local line order (309, 5, 377, 148, 574, 578,
    // 581, 573, 579); the console-only 547 arm sits last, which is where ARTIST's hoisted-string numbering puts it.
    void CrashedHudState::UpdatePermenant()
    {
        const CgsModule::Event* lpEvent;     // cpp:771
        s32 liEventSize;                     // :772
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);   // :773
        while (lpEvent != 0)
        {
            switch (liEventId)
            {

            case 309:
            {
                // The access pointers and the cache are fetched through their header-inline accessors first (ARTIST
                // 0x824813A4..0x824813F0 run both asserts before the flag tests).
                const GuiEventGameCompleted* lpCompleteEvent = reinterpret_cast<const GuiEventGameCompleted*>(lpEvent);
                const GuiCache* lpCache = mpStateInterface->GetAccessPointers()->GetGuiCache();
                if (lpCompleteEvent->mbComplete == true && lpCompleteEvent->mbCompletionSequenceShown == false &&
                    lpCache->GetGameMode() == BrnGameState::GameStateModuleIO::E_MODE_NONE)
                    SendStateEvent("PAUSE");
                break;
            }

            case 5:
            {
                const CgsGui::GuiEventControllerInputDown* lpControllerEvent =
                    reinterpret_cast<const CgsGui::GuiEventControllerInputDown*>(lpEvent);
                if (lpControllerEvent->miButtonId == E_GAMEINPUTACTIONS_GUI_SELECT)
                    mbInImpactTime = true;
                break;
            }

            case 377:
            {
                const GuiPlayerCrashingStateChangeEvent* lpPlayerCrashingStateChangeEvent =
                    reinterpret_cast<const GuiPlayerCrashingStateChangeEvent*>(lpEvent);
                if (lpPlayerCrashingStateChangeEvent->meCurrentState == GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_LEAVE_CRASHED ||
                    lpPlayerCrashingStateChangeEvent->meCurrentState == GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_LEAVE_TAKEDOWN)
                    SendStateEvent("END_CRASH");
                break;
            }

            case 148:
            {
                const GuiEventShowHideHud* lpHideHudMsg = reinterpret_cast<const GuiEventShowHideHud*>(lpEvent);
                if (lpHideHudMsg->mbShow == false)
                    SendStateEvent("PAUSE");
                break;
            }

            case 291:
            case 320:
                SendStateEvent("PAUSE");
                break;

            case 574:
            {
                const GuiChallengeStartEvent* lpChallengeEvent = reinterpret_cast<const GuiChallengeStartEvent*>(lpEvent);
                CGS_ASSERT_AT(lpChallengeEvent != 0, "lpChallengeEvent", CGS_ARTIST_FILE, 869);
                if (lpChallengeEvent->mbIsLocalHost == false)
                    StartFreeburnChallengeTicker();
                break;
            }

            case 576:
                StartFreeburnChallengeTicker();
                break;

            case 578:
            {
                // DWARF local lClearTicker (cpp:861).
                GuiEventTickerClearMessages lClearTicker;
                lClearTicker.mbForceFadeOut = false;
                lClearTicker.mbDeleteChallengeMessages = true;
                mpStateInterface->OutputGuiEvent(lClearTicker);
                break;
            }

            case 581:
            {
                const FreeburnChallengeManager* lpChallengeManager = mpCache->GetFreeburnChallengeManager();
                if (lpChallengeManager->IsActive() == true)
                    StartFreeburnChallengeTicker();
                break;
            }

            case 573:
            {
                const GuiChallengeSelectedEvent* lpSelectEvent = reinterpret_cast<const GuiChallengeSelectedEvent*>(lpEvent);
                switch (lpSelectEvent->meAction)
                {
                case GuiChallengeSelectedEvent::E_ACTION_CHOSEN:
                case GuiChallengeSelectedEvent::E_ACTION_CANCELED:
                case GuiChallengeSelectedEvent::E_ACTION_HIDDEN:
                    break;
                case GuiChallengeSelectedEvent::E_ACTION_SHOWN:
                    StartFreeburnChallengeTicker();
                    break;
                default:
                    CGS_FAIL_STREAM_AT("Unknown freeburn challenge selector action " << lpSelectEvent->meAction, CGS_ARTIST_FILE, 937);
                    break;
                }
                break;
            }

            case 579:
            {
                // DWARF local lClearTicker (cpp:919).
                GuiEventTickerClearMessages lClearTicker;
                lClearTicker.mbForceFadeOut = false;
                lClearTicker.mbDeleteChallengeMessages = true;
                mpStateInterface->OutputGuiEvent(lClearTicker);
                break;
            }

            case 547:
                mbCrashIsSkippable = true;
                if (meInternalState > E_CRASHINTERNALSTATE_SETUPSTATE)
                    mSkipPromptAnimator.Run("transIn");
                break;

            default:
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // Post the running free-burn challenge to the ticker: clear the ticker's challenge lines,
    // format the challenge description under "CHALLENGE_TICKER_STRING_DESCRIPTION" (its
    // positional markers filled with the player count and each action's first target value),
    // then queue "<title> : <description>" four times, prefixed "--- COMPLETED ---" when the
    // local player has already completed this challenge.
    void CrashedHudState::StartFreeburnChallengeTicker()
    {
        // DWARF BrnCrashedHudState.cpp:1182..:1234 gives the locals and their order.
        GuiEventTickerClearMessages lClearTicker;
        lClearTicker.mbForceFadeOut = false;
        lClearTicker.mbDeleteChallengeMessages = true;
        mpStateInterface->OutputGuiEvent(lClearTicker);

        const FreeburnChallengeManager* lpChallengeManager = mpCache->GetFreeburnChallengeManager();
        const BrnResource::ChallengeListEntry* lpChallenge = lpChallengeManager->GetCurrentChallenge();

        // ARTIST leaves the arrays uninitialised (no store before the first SnPrintf, 0x8247D4CC..0x8247D4EC):
        // FormatAndAddText receives all four pairs but reads only liParamCount of them.
        char lacParamBuffers[4][64];
        CgsLanguage::LanguageManager::ParameterFormatType laeParamTypes[4];

        CgsCore::SnPrintf(lacParamBuffers[0], sizeof(lacParamBuffers[0]), "%d", lpChallenge->GetNumPlayers());
        lacParamBuffers[0][sizeof(lacParamBuffers[0]) - 1] = 0;
        laeParamTypes[0] = CgsLanguage::LanguageManager::E_FORMAT_INTEGER;

        s32 liParamCount = 1;
        for (s32 liActionIndex = 0; liActionIndex < lpChallenge->GetNumActions(); ++liActionIndex)
        {
            const BrnResource::ChallengeListEntryAction* lpAction = lpChallenge->GetAction(liActionIndex);
            if (lpAction->GetNumTargets() != 0)
            {
                CgsCore::SnPrintf(lacParamBuffers[liParamCount], sizeof(lacParamBuffers[0]), "%d",
                                  lpAction->GetTargetValue(0));
                lacParamBuffers[liParamCount][sizeof(lacParamBuffers[0]) - 1] = 0;
                laeParamTypes[liParamCount] = CgsLanguage::LanguageManager::E_FORMAT_INTEGER;
                ++liParamCount;
            }
        }

        mpStateInterface->GetLanguageManager()->FormatAndAddText(
            "CHALLENGE_TICKER_STRING_DESCRIPTION",
            lpChallenge->GetDescriptionStringID(),
            CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP,
            liParamCount,
            lacParamBuffers[0], laeParamTypes[0],
            lacParamBuffers[1], laeParamTypes[1],
            lacParamBuffers[2], laeParamTypes[2],
            lacParamBuffers[3], laeParamTypes[3]);

        s32 CurrentChallengeBitIndex =
            mpCache->GetFreeburnChallengeList()->GetChallengeIndex(lpChallenge->GetChallengeID());

        GuiEventTickerCustomMessage lTickerMessage;
        lTickerMessage.Construct(true, false, true, true);

        // The local player's completed-challenge bit: FastBitArray<2000>::IsBitSet, inlined with
        // its own streamed range assert (CgsFastBitArray.h:396, ARTIST 0x8247D660..0x8247D7C8).
        if (lpChallengeManager->GetCompletedChallengesData()->GetLocalPlayerCompletionStatus()->IsBitSet(CurrentChallengeBitIndex))
        {
            lTickerMessage.AddString("--- COMPLETED --- %1 : %2", GuiEventTickerCustomMessage::E_STRINGTYPE_TEXT);
        }
        else
        {
            lTickerMessage.AddString("%1 : %2", GuiEventTickerCustomMessage::E_STRINGTYPE_TEXT);
        }
        lTickerMessage.AddString(lpChallenge->GetTitleStringID(), GuiEventTickerCustomMessage::E_STRINGTYPE_STRINGID);
        lTickerMessage.AddString("CHALLENGE_TICKER_STRING_DESCRIPTION", GuiEventTickerCustomMessage::E_STRINGTYPE_STRINGID);

        // The finished record is queued four times (DWARF lists four calls; ARTIST has four memcpy + AddEvent groups).
        mpStateInterface->OutputGuiEvent(lTickerMessage);
        mpStateInterface->OutputGuiEvent(lTickerMessage);
        mpStateInterface->OutputGuiEvent(lTickerMessage);
        mpStateInterface->OutputGuiEvent(lTickerMessage);
    }
}
